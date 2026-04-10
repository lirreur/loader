# Auth Contract

POST `/api/auth`

Request body:

```json
{
  "login": "string (profile login OR firebase email, optional if email provided)",
  "email": "string (firebase email, optional alternative to login)",
  "password": "string",
  "hwid": "string"
}
```

Response body:

```json
{
  "success": true,
  "subscriptionStatus": "active",
  "subscriptionActive": true,
  "subscriptionUntil": "2026-12-31T23:59:59.000Z",
  "message": "Authorized"
}
```
