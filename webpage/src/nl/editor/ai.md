# AI-ondersteuning

Je kunt ervoor kiezen om je favoriete AI-model (LLM) te gebruiken om je te helpen met je notities.
There is built-in support for **[OpenRouter](https://openrouter.ai/)**,
**[Groq](https://groq.com/)** (because you can get free API keys) and **[OpenAI](https://openai.com/)**,
but the internal API is designed to be easily extendable to other AI models with scripts.
Er zijn verschillende scripts voor AI-backend-integraties beschikbaar in de script-opslagplaats om je op weg te helpen.

::: tip
De **OpenAI-voltooiings-API** is geïmplementeerd om te worden gebruikt in **scripts**.
Zo kun je doen wat je wilt en ermee experimenteren.
:::

- Er is een **AI-werkbalk** en een sectie in het **Hoofdmenu bewerken**, waar je de service aan kunt zetten, en de AI-backend en het AI-model selecteren
- You can add an [OpenRouter](https://openrouter.ai/settings/keys), [Groq](https://groq.com/) or [OpenAI](https://openai.com/) API key in **AI settings**
  - Look for more **AI backend integrations**, like _Ollama_ and _llama.cpp_ in the script repository
- Gebruik het nieuwe scriptcommando 'script.aiComplete(prompt)' naar je eigen idee
  - Voor meer informatie kun je de
    [Documentatie voor scripts](.. /scripting/methods-and-objects.md#use-a-completion-prompt-on-the-currently-selected-ai-model) bestuderen
- In de **script-opslagplaats** is er om te beginnen een script
  [AI-automatische voltooiing](https://github.com/qownnotes/scripts/tree/master/ai-autocompletion),
  die het geselecteerde AI-model gebruikt om **de huidige selectie automatisch aan te vullen** in de tekstbewerking van de notitie,
  en een script [AI Text Tool](https://github.com/qownnotes/scripts/tree/master/ai-text-tool),
  die het geselecteerde AI-model gebruikt om **de huidige selectie te verwerken** in de tekstbewerking van de notitie,
  bijvoorbeeld om het samen te vatten, te vertalen of om typefouten en grammaticale fouten te herstellen

![ai-instellingen](/img/editor/ai-settings.webp)

## OpenRouter free models

OpenRouter is listed first in AI settings. Create an API key, enter it there, and use
the connection test. Then select **OpenRouter** in the AI toolbar and enable AI.
API keys are stored encrypted, like the other built-in providers.

The default OpenRouter model, `openrouter/free`, routes requests only to available
free models. It is the best option if you do not want to depend on a particular
free model remaining available. You can also select:

- `google/gemma-4-26b-a4b-it:free` — an efficient instruction-following model for note editing
- `google/gemma-4-31b-it:free` — a larger model for summarizing, rewriting and organizing notes
- `liquid/lfm-2.5-2.6b:free` — a compact model for extracting information from notes

These models have zero input and output token prices when added, but perpetual free
hosting cannot be guaranteed. Free variants can be retired or rate-limited. QOwnNotes
does not configure a fallback to paid models. See OpenRouter's
[free model documentation](https://openrouter.ai/docs/guides/routing/model-variants/free).

Note text submitted to AI is sent to OpenRouter and the selected model provider.
Review their privacy and data policies before sending sensitive notes.

## MCP Server

QOwnNotes includes a built-in **MCP (Model Context Protocol) server** that allows external AI agents
to access your notes over HTTP with Server-Sent Events (SSE) transport.

You can enable and configure the MCP server in the **AI / MCP server** settings page.

- **Enable/disable** the MCP server
- **Configure the port** (default: 22226)
- **Bearer token authentication** — a security token is auto-generated and must be included as a
  `Bearer` token in the `Authorization` header of all requests

### Available MCP Tools

The MCP server exposes the following tools to AI agents:

- **`search_notes`** — Full-text search across all notes in the current note folder.
  Accepts a `query` string parameter and an optional `limit` (default 20).
  Returns matching note names and a short preview of each.
- **`fetch_note`** — Retrieve the full content of a single note by `name` or `id`.
  Returns the note text, file name, and note ID.

### Connecting an AI Agent

AI agents connect to the MCP server using the HTTP+SSE transport:

1. **SSE endpoint**: `GET http://localhost:22226/sse`  
   Opens a Server-Sent Events stream. The server sends an `endpoint` event containing
   the URL for sending JSON-RPC messages.
2. **Message endpoint**: `POST http://localhost:22226/message?sessionId=<id>`  
   Send MCP JSON-RPC requests here. The response is delivered over the SSE stream.

All requests must include the header:

```
Authorization: Bearer <your-security-token>
```

### Example `curl` Requests

Set the token and port first:

```bash
export TOKEN="your-mcp-token"
export PORT=22226
```

Open the SSE stream in one terminal:

```bash
curl -N \
  -H "Accept: text/event-stream" \
  -H "Authorization: Bearer $TOKEN" \
  "http://localhost:$PORT/sse"
```

The server will send an `endpoint` event containing a URL like:

```text
event: endpoint
data: http://localhost:22226/message?sessionId=3d8c7b0e-...
```

Use the `sessionId` from that event in the following requests. The `POST` request itself returns
`202 Accepted`; the JSON-RPC response is delivered over the SSE stream.

Initialize the MCP session:

```bash
curl \
  -X POST \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer $TOKEN" \
  --data '{
    "jsonrpc": "2.0",
    "id": 1,
    "method": "initialize",
    "params": {}
  }' \
  "http://localhost:$PORT/message?sessionId=3d8c7b0e-..."
```

List the available MCP tools:

```bash
curl \
  -X POST \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer $TOKEN" \
  --data '{
    "jsonrpc": "2.0",
    "id": 2,
    "method": "tools/list",
    "params": {}
  }' \
  "http://localhost:$PORT/message?sessionId=3d8c7b0e-..."
```

Search notes:

```bash
curl \
  -X POST \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer $TOKEN" \
  --data '{
    "jsonrpc": "2.0",
    "id": 3,
    "method": "tools/call",
    "params": {
      "name": "search_notes",
      "arguments": {
        "query": "meeting notes",
        "limit": 5
      }
    }
  }' \
  "http://localhost:$PORT/message?sessionId=3d8c7b0e-..."
```

Fetch a note by name:

```bash
curl \
  -X POST \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer $TOKEN" \
  --data '{
    "jsonrpc": "2.0",
    "id": 4,
    "method": "tools/call",
    "params": {
      "name": "fetch_note",
      "arguments": {
        "name": "Daily Journal"
      }
    }
  }' \
  "http://localhost:$PORT/message?sessionId=3d8c7b0e-..."
```

Fetch a note by ID:

```bash
curl \
  -X POST \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer $TOKEN" \
  --data '{
    "jsonrpc": "2.0",
    "id": 5,
    "method": "tools/call",
    "params": {
      "name": "fetch_note",
      "arguments": {
        "id": 123
      }
    }
  }' \
  "http://localhost:$PORT/message?sessionId=3d8c7b0e-..."
```
