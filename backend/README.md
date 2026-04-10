# Backend Setup (Next.js + Firebase)

## 1) Environment

Copy `backend/.env.example` to `backend/.env.local` and fill:

- `FIREBASE_PROJECT_ID`
- `FIREBASE_CLIENT_EMAIL`
- `FIREBASE_PRIVATE_KEY`
- `FIREBASE_WEB_API_KEY`
- `FIREBASE_USERS_COLLECTION` (default: `users`)

## 2) Install and run

```powershell
cd backend
npm.cmd install
npm.cmd run dev
```

## 3) Firestore data model

Collection: `users` (or your value from `FIREBASE_USERS_COLLECTION`)  
Document ID: Firebase Auth `uid`

Recommended fields:

- `login` (string, unique, lower-case; optional if you authenticate by email only)
- `email` (string, same as Firebase Auth user email)
- `hwid` (string | null)
- `subscription_until` (Timestamp or ISO string)

## 4) Auth request format

POST `/api/auth`

```json
{
  "login": "player_login_or_email@example.com",
  "password": "password",
  "hwid": "device-id"
}
```

You can also send `email` instead of `login`.

Flow:

1. Resolve user by `login`, `username`, or email-like fields in `users`
2. Sign in with Firebase email/password via Identity Toolkit API
3. Verify returned `uid` against profile `uid` (or create profile by `uid` if missing)
4. HWID bind/check
5. Return subscription status
