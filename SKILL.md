---
name: api-diagnostic-poc
description: Operate the local API diagnostic POC: generate the JSON API database, run the Vue/C++ server, process natural-language API selection, handle session credentials, and send selected API requests. Use when Codex needs to work with this repository's API calling, session state, token handling, LLM selector, or frontend/backend workflow.
---

# API Diagnostic POC

Run commands from the repository root.

## Run The System

Build and start the C++ backend with the Vue UI:

```bash
cmake -S . -B build
cmake --build build
./poc-server
```

Open `http://127.0.0.1:8000`.

## Generate Database

Use the UI button or call:

```bash
curl -X POST http://127.0.0.1:8000/api/generate-db
```

The database is JSON-only and contains these target APIs:

- `/v1.0/users`
- `/v1.0/servicePrincipals`
- `/v1.0/identity/conditionalAccess/policies`

Do not use full YAML parsing unless the user asks to expand beyond the small fixed target set. The C++ backend currently writes the fixed JSON target set with `baseUrl`, `path`, and `params`.

## Query Loop

Send natural language to:

```bash
POST /api/query
{"sessionId":"optional","query":"test users top 1"}
```

Responses use:

- `need_followup`: ask the user the returned `question`
- `need_credential`: show selected API and collect credentials through manual token input, or MSAL.js when configured
- `sent`: show HTTP response

The selector uses `OPENAI_API_KEY` when available. It first asks the LLM to choose the API, then sends the selected API entry from `data/api_db.json` back to the LLM so it extracts supported params and values from the same user input. Without `OPENAI_API_KEY`, use the local heuristic selector/parser.

The query loop lives in `src/agent.cpp`. The LLM sees `runtime/AGENT_PROMPT.md` as its runtime system prompt. If a response is `need_followup`, the next `/api/query` call with the same `sessionId` is combined with the original query and re-evaluated.

## Send Requests

The Vue frontend uses manual token input by default. If `static/index.html` has a real Microsoft Entra SPA `clientId`, it uses MSAL.js instead with redirect URI `http://127.0.0.1:8000`.

Send credentials to the backend only from the browser after the user pastes a token or MSAL acquires one:

```bash
POST /api/credential
{"sessionId":"id","token":"access-token","selection":{"api":"users","params":{"top":"1"}}}
```

The C++ backend stores the access token in memory for that session, attaches `Authorization: Bearer <token>`, sends the selected API with libcurl, and returns the raw and parsed response.

## Backend Files

- `src/main.cpp`: entrypoint and self-check
- `src/http_server.cpp`: routes, static file serving, session/token storage
- `src/agent.cpp`: LLM/heuristic API selection and follow-up loop
- `src/api_client.cpp`: request construction and libcurl sending
- `src/api_db.cpp`: fixed JSON database
- `runtime/AGENT_PROMPT.md`: runtime prompt for frontend inquiries

## Session/Auth Rules

- Keep follow-up state in the HTTP server session map.
- Store/cache access tokens in memory only.
- Clear credentials with `POST /api/logout`.
- Never persist tokens to disk.

## Verification

Run `./poc-server --self-check` after changes.
