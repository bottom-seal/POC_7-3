# API Diagnostic POC

Small HackMD POC for diagnosing whether a product issue is likely API compatibility, cloud server behavior, or product behavior. It has a Vue browser UI, a C++ backend, JSON-only API metadata, API selection, credential handling, request sending, and session memory.

## Reproduce The Environment

Requirements:

- CMake 3.16 or newer
- C++17 compiler
- nlohmann-json
- libcurl
- Browser with network access to load Vue from CDN
- `OPENAI_API_KEY` is optional; without it the backend uses a small heuristic selector

```bash
cmake -S . -B build
cmake --build build
./poc-server
```

Open:

```bash
http://127.0.0.1:8000
```

Optional LLM selection:

```bash
export OPENAI_API_KEY='YOUR_API_KEY'
export OPENAI_MODEL='gpt-4.1-mini'
```

Auth options:

- Default: paste a Microsoft Graph access token in the UI when prompted.
- Optional Microsoft login: configure MSAL.js with a Microsoft Entra SPA app registration.

Microsoft login setup:

1. Register a Microsoft Entra single-page application.
2. Add redirect URI `http://127.0.0.1:8000`.
3. Replace `YOUR_ENTRA_SPA_CLIENT_ID` in `static/index.html`.
4. Grant delegated Graph permissions needed for the target APIs, such as `User.Read.All`, `Application.Read.All`, and `Policy.Read.All`.

If `YOUR_ENTRA_SPA_CLIENT_ID` is unchanged, the UI automatically uses manual token input instead of MSAL login.

Run the smoke test:

```bash
./poc-server --self-check
```

## Backend Layout

- `src/main.cpp`: process entrypoint and smoke self-check
- `src/http_server.cpp`: local HTTP routes and in-memory session/token store
- `src/agent.cpp`: natural-language API selection and follow-up query loop
- `src/api_client.cpp`: request building and live API sending
- `src/api_db.cpp`: fixed JSON API database generation/loading
- `runtime/AGENT_PROMPT.md`: runtime instructions shown to the LLM for frontend inquiries

## Backend Endpoints

- `POST /api/generate-db`: writes `data/api_db.json`
- `POST /api/query`: accepts natural language and returns either a follow-up question or selected API/request
- `POST /api/credential`: receives the access token from the browser, stores it for the session, and sends the selected API
- `POST /api/logout`: clears the session token

## Agent Loop

`src/agent.cpp` runs selection in two stages when `OPENAI_API_KEY` is set:

1. Ask the LLM to choose the most confident supported API.
2. Load that API entry from `data/api_db.json` and ask the LLM to extract supported params and values from the same user input.

Without `OPENAI_API_KEY`, the same flow falls back to a small heuristic selector/parser.

## Scope

The JSON database currently contains only:

- `/v1.0/users`
- `/v1.0/servicePrincipals`
- `/v1.0/identity/conditionalAccess/policies`

Full YAML parsing is intentionally skipped for now. The C++ database generator writes the checked-in fixed JSON target set with only `baseUrl`, `path`, and `params`.
