import { NextRequest, NextResponse } from "next/server";
import { CollectionReference, DocumentData, QueryDocumentSnapshot, Timestamp } from "firebase-admin/firestore";
import {
  getFirebaseAuth,
  getFirebaseFirestore,
  getFirebaseUsersCollectionName,
  getFirebaseWebApiKey,
} from "../../../lib/firebase";

type AuthBody = {
  login?: string;
  email?: string;
  username?: string;
  password?: string;
  hwid?: string;
};

type ProfileRow = {
  login?: string | null;
  username?: string | null;
  email?: string | null;
  mail?: string | null;
  userEmail?: string | null;
  uid?: string | null;
  hwid: string | null;
  subscription_until?: string | number | Timestamp | null;
};

export const runtime = "nodejs";

type UsersCollection = CollectionReference<DocumentData>;
type UsersDoc = QueryDocumentSnapshot<DocumentData>;

function parseSubscriptionUntil(value: ProfileRow["subscription_until"]): number | null {
  if (!value) {
    return null;
  }
  if (value instanceof Timestamp) {
    return value.toMillis();
  }
  if (typeof value === "number") {
    return value > 1_000_000_000_000 ? value : value * 1000;
  }
  const parsed = Date.parse(value);
  return Number.isFinite(parsed) ? parsed : null;
}

function normalize(value: string | null | undefined): string | null {
  const normalized = value?.trim().toLowerCase() ?? "";
  return normalized.length > 0 ? normalized : null;
}

function isLikelyEmail(value: string): boolean {
  return value.includes("@");
}

function getProfileEmail(profile: ProfileRow): string | null {
  return normalize(profile.email) ?? normalize(profile.mail) ?? normalize(profile.userEmail);
}

function getProfileUid(profile: ProfileRow, profileDoc: UsersDoc): string {
  return profile.uid?.trim() || profileDoc.id;
}

function makeUnauthorizedResponse(message = "Invalid credentials") {
  return NextResponse.json(
    {
      success: false,
      subscriptionStatus: "none",
      subscriptionActive: false,
      message,
    },
    { status: 401 },
  );
}

async function findProfileByIdentity(usersRef: UsersCollection, identity: string): Promise<UsersDoc | null> {
  const lookupOrder = isLikelyEmail(identity)
    ? ["email", "mail", "userEmail", "login", "username"]
    : ["login", "username", "email", "mail", "userEmail"];

  for (const field of lookupOrder) {
    const query = await usersRef.where(field, "==", identity).limit(1).get();
    if (!query.empty) {
      return query.docs[0];
    }
  }

  return null;
}

async function signInWithFirebaseEmail(email: string, password: string, webApiKey: string) {
  const response = await fetch(
    `https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=${encodeURIComponent(webApiKey)}`,
    {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
      },
      body: JSON.stringify({
        email,
        password,
        returnSecureToken: true,
      }),
      cache: "no-store",
    },
  );

  const data = (await response.json()) as { localId?: string };
  return { ok: response.ok, data };
}

export async function POST(req: NextRequest) {
  let body: AuthBody;
  try {
    body = (await req.json()) as AuthBody;
  } catch {
    return NextResponse.json(
      {
        success: false,
        subscriptionStatus: "none",
        subscriptionActive: false,
        message: "Invalid JSON payload",
      },
      { status: 400 },
    );
  }

  const rawIdentity = body.login?.trim() || body.username?.trim() || body.email?.trim();
  const rawPassword = body.password?.trim();
  const rawHwid = body.hwid?.trim();

  if (!rawIdentity || !rawPassword || !rawHwid) {
    return NextResponse.json(
      {
        success: false,
        subscriptionStatus: "none",
        subscriptionActive: false,
        message: "Missing login/email, password or HWID",
      },
      { status: 400 },
    );
  }

  let firestore: ReturnType<typeof getFirebaseFirestore>;
  let firebaseAuth: ReturnType<typeof getFirebaseAuth>;
  let webApiKey: string;
  let usersCollectionName: string;
  try {
    firestore = getFirebaseFirestore();
    firebaseAuth = getFirebaseAuth();
    webApiKey = getFirebaseWebApiKey();
    usersCollectionName = getFirebaseUsersCollectionName();
  } catch (error) {
    return NextResponse.json(
      {
        success: false,
        subscriptionStatus: "none",
        subscriptionActive: false,
        message: error instanceof Error ? error.message : "Firebase configuration error",
      },
      { status: 500 },
    );
  }

  const normalizedIdentity = rawIdentity.toLowerCase();
  const usersRef = firestore.collection(usersCollectionName);

  let profileDoc = await findProfileByIdentity(usersRef, normalizedIdentity);
  let profile = (profileDoc?.data() as ProfileRow | undefined) ?? null;
  let profileUid = profileDoc && profile ? getProfileUid(profile, profileDoc) : null;
  let profileEmail = profile ? getProfileEmail(profile) : null;

  let authEmail = profileEmail;
  if (!authEmail && isLikelyEmail(normalizedIdentity)) {
    authEmail = normalizedIdentity;
  }
  if (!authEmail && profileUid) {
    try {
      const userByUid = await firebaseAuth.getUser(profileUid);
      authEmail = normalize(userByUid.email);
    } catch {
      return makeUnauthorizedResponse();
    }
  }
  if (!authEmail) {
    return makeUnauthorizedResponse();
  }

  const signInResult = await signInWithFirebaseEmail(authEmail, rawPassword, webApiKey);
  if (!signInResult.ok || !signInResult.data.localId) {
    return makeUnauthorizedResponse();
  }

  const firebaseUid = signInResult.data.localId;
  if (profileUid && firebaseUid !== profileUid) {
    return makeUnauthorizedResponse();
  }
  profileUid = profileUid || firebaseUid;

  let firebaseEmail: string | null = authEmail;
  try {
    const userRecord = await firebaseAuth.getUser(profileUid);
    firebaseEmail = normalize(userRecord.email) || authEmail;
  } catch {
    return makeUnauthorizedResponse();
  }

  if (!profileDoc) {
    const uidSnapshot = await usersRef.doc(profileUid).get();
    if (uidSnapshot.exists) {
      profileDoc = uidSnapshot as UsersDoc;
      profile = profileDoc.data() as ProfileRow;
      profileEmail = getProfileEmail(profile);
    }
  }

  if (!profileDoc) {
    const inferredLogin = isLikelyEmail(normalizedIdentity) ? normalizedIdentity.split("@")[0] : normalizedIdentity;
    try {
      await usersRef.doc(profileUid).set(
        {
          uid: profileUid,
          login: inferredLogin,
          email: firebaseEmail,
          hwid: rawHwid,
          subscription_until: null,
        } satisfies Partial<ProfileRow>,
        { merge: true },
      );
      const created = await usersRef.doc(profileUid).get();
      if (created.exists) {
        profileDoc = created as UsersDoc;
        profile = profileDoc.data() as ProfileRow;
        profileEmail = getProfileEmail(profile);
      }
    } catch {
      return NextResponse.json(
        {
          success: false,
          subscriptionStatus: "none",
          subscriptionActive: false,
          message: "Failed to create profile",
        },
        { status: 500 },
      );
    }
  }

  if (!profile) {
    profile = {
      uid: profileUid,
      login: normalizedIdentity,
      email: firebaseEmail,
      hwid: rawHwid,
      subscription_until: null,
    };
  }

  if (!profile.uid || !profileEmail) {
    const patch: Partial<ProfileRow> = {};
    if (!profile.uid) {
      patch.uid = profileUid;
    }
    if (!profileEmail && firebaseEmail) {
      patch.email = firebaseEmail;
    }
    if (Object.keys(patch).length > 0) {
      try {
        await usersRef.doc(profileUid).set(patch, { merge: true });
        profile = { ...profile, ...patch };
        profileEmail = profileEmail || patch.email || null;
      } catch {
        return NextResponse.json(
          {
            success: false,
            subscriptionStatus: "none",
            subscriptionActive: false,
            message: "Failed to sync profile",
          },
          { status: 500 },
        );
      }
    }
  }

  if (profile.hwid && profile.hwid !== rawHwid) {
    return NextResponse.json(
      {
        success: false,
        subscriptionStatus: "none",
        subscriptionActive: false,
        message: "Invalid HWID",
      },
      { status: 403 },
    );
  }

  if (!profile.hwid) {
    try {
      await usersRef.doc(profileUid).set(
        {
          hwid: rawHwid,
          uid: profileUid,
          email: profileEmail || firebaseEmail,
        } satisfies Partial<ProfileRow>,
        { merge: true },
      );
      profile = {
        ...profile,
        hwid: rawHwid,
      };
    } catch {
      return NextResponse.json(
        {
          success: false,
          subscriptionStatus: "none",
          subscriptionActive: false,
          message: "Failed to bind HWID",
        },
        { status: 500 },
      );
    }
  }

  const subscriptionUntilMs = parseSubscriptionUntil(profile.subscription_until);
  const subscriptionActive = subscriptionUntilMs !== null && subscriptionUntilMs > Date.now();
  const subscriptionStatus = subscriptionActive ? "active" : "expired";
  const subscriptionUntilIso = subscriptionUntilMs ? new Date(subscriptionUntilMs).toISOString() : null;

  return NextResponse.json(
    {
      success: true,
      subscriptionStatus,
      subscriptionActive,
      subscriptionUntil: subscriptionUntilIso,
      message: subscriptionActive ? "Authorized" : "Subscription expired",
    },
    { status: 200 },
  );
}
