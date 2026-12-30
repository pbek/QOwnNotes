# Soporte de IA

Puede optar por utilizar su modelo de IA favorito (LLM) para ayudarle con sus notas.
There is built-in support for **[OpenRouter](https://openrouter.ai/)**,
**[Groq](https://groq.com/)** (because you can get free API keys) and **[OpenAI](https://openai.com/)**,
but the internal API is designed to be easily extendable to other AI models with scripts.
Hay varios scripts de integración de backend de IA disponibles en el repositorio de scripts para que pueda comenzar.

::: tip
La **API de finalización de OpenAI** se implementó para utilizarse en **scripts**.
De esta manera puede hacer lo que quiera y experimentar con ella.
:::

- Hay una **barra de herramientas de IA** y una sección en el **menú principal Editar**, en donde puede activar
  el servicio activado y seleccionar el backend y el modelo de IA
- You can add an [OpenRouter](https://openrouter.ai/settings/keys), [Groq](https://groq.com/) or [OpenAI](https://openai.com/) API key in **AI settings**
  - Busque más **integraciones de backend de IA**, como _Ollama_ y _llama.cpp_ en el repositorio de scripts
- Utilice la nueva orden de secuencias de comandos "script.aiComplete(prompt)" de acuerdo con su propia imaginación
  - Para más información, por favor revise la
    [documentación de secuencias de órdenes](../scripting/methods-and-objects.md#use-a-completion-prompt-on-the-currently-selected-ai-model)
- En el **repositorio de scripts**, como primer paso, hay un script de
  [finalización automática de IA](https://github.com/qownnotes/scripts/tree/master/ai-autocompletion),
  que utiliza el modelo de IA seleccionado para **completar automáticamente la selección actual** en la edición del texto de la nota,
  y un script de [herramienta de texto de IA](https://github.com/qownnotes/scripts/tree/master/ai-text-tool),
  que utiliza el modelo de IA seleccionado para **procesar la selección actual** en la edición del texto de la nota,
  por ejemplo para resumirlo, traducirlo o corregir errores tipográficos y gramaticales

![ai-settings](/img/editor/ai-settings.webp)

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

## Servidor MCP

QOwnNotes incluye un servidor **MCP (Protocolo de Contexto de Modelo)** integrado que permite a los agentes de IA externos acceder a sus notas a través de HTTP con transporte de Eventos Enviados por el Servidor (SSE).

Puede habilitar y configurar el servidor MCP en la página de configuración **Servidor de IA/MCP**.

- **Active/desactive** el servidor MCP
- **Configure el puerto** (por defecto: 22226)
- **Autenticación con token de portador**: se genera automáticamente un token de seguridad que debe incluirse como token de portador en el encabezado de autorización de todas las solicitudes

### Herramientas MCP disponibles

El servidor MCP expone las siguientes herramientas a los agentes de IA:

- **`search_notes`** — Búsqueda de texto completo en todas las notas de la carpeta de notas actual.
  Acepta un parámetro de cadena `query` y un límite opcional `limit` (por defecto 20).
  Devuelve los nombres de las notas coincidentes y una breve vista previa de cada una.
- **`fetch_note`** — Recupera el contenido completo de una sola nota por `name` o `id`.
  Devuelve el texto, nombre de archivo e identificador de la nota.

### Conectar un agente de IA

Los agentes de IA se conectan al servidor MCP mediante el protocolo de transporte HTTP+SSE:

1. **Endpoint SSE**: `GET http://localhost:22226/sse` Abre un flujo de eventos enviados por el servidor. El servidor envía un evento `endpoint` que contiene
   la URL para enviar mensajes JSON-RPC.
2. **Endpoint de mensajes**: `POST http://localhost:22226/message?sessionId=<id>`  
   Envíe aquí las solicitudes JSON-RPC de MCP. La respuesta se transmite a través del flujo SSE.

Todas las solicitudes deben incluir el encabezado:

```
Authorization: Bearer <your-security-token>
```

### Ejemplo de solicitudes `curl`

Primero, establezca el token y puerto:

```bash
export TOKEN="su-token-mcp"
export PORT=22226
```

Abra el flujo SSE en una terminal:

```bash
curl -N \
  -H "Accept: text/event-stream" \
  -H "Authorization: Bearer $TOKEN" \
  "http://localhost:$PORT/sse"
```

El servidor enviará un evento `endpoint` que contiene una URL similar a:

```text
event: endpoint
data: http://localhost:22226/message?sessionId=3d8c7b0e-...
```

Utilice el `sessionId` de ese evento en las siguientes solicitudes. La solicitud `POST` devuelve
`202 Accepted`; la respuesta JSON-RPC se entrega a través del flujo SSE.

Inicializar la sesión MCP:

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

Listar las herramientas MCP disponibles:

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

Buscar notas:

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

Obtener una nota por nombre:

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

Obtener una nota por ID:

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
