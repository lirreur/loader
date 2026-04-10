# Loader Monorepo Structure

```text
loader/
|- .gitignore
|- backend/                       # Next.js API (auth + subscription status)
|  |- .env.example
|  |- README.md
|  \- app/
|     \- api/
|        \- auth/
|           \- route.ts
|  |- lib/
|  |  \- supabase.ts
|  \- supabase/
|     \- migrations/
|        \- 0001_profiles.sql
|- loader-client/                 # C++20 desktop client (ImGui/DX11/WinHTTP)
|  |- include/
|  |  |- app/
|  |  |  \- app_state.hpp
|  |  |- network/
|  |  |  \- api_client.hpp
|  |  \- system/
|  |     \- hwid.hpp
|  |  \- ui/
|  |     \- sakura_theme.hpp
|  |- src/
|  |  |- app/
|  |  |  \- app_state.cpp
|  |  |- network/
|  |  |  \- api_client.cpp
|  |  \- system/
|  |     \- hwid.cpp
|  |  \- ui/
|  |     \- sakura_theme.cpp
|  |  \- main.cpp
|  \- CMakeLists.txt
|- injection-module/              # Reserved for process module (to be designed next)
\- shared/                        # Shared DTO/contracts between backend and client
```
