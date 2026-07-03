# Project Agent Instructions

Use this repository as a local POC for API diagnostic workflows.

Safety:

- Do not ask for OAuth tokens unless the user explicitly wants to send a live request.
- Do not send live API requests unless the user explicitly asks.
- Do not modify Microsoft 365 or Microsoft Entra resources.
- Keep secrets in environment variables, not files.
- Treat pasted access tokens as session-only data.

General workflow:

- Run commands from the repository root.
- Build with `cmake -S . -B build && cmake --build build`.
- Start the POC with `./poc-server`.
- Use `SKILL.md` for API calling, credential, session, and LLM-selection details.
