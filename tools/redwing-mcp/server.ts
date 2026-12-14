// An MCP server (stdio) that lets Claude drive Redwing through its remote control (Source/Api, docs/API.md).
// Run with bun: bun tools/redwing-mcp/server.ts
// Tools: daw_start, daw_call, daw_methods, daw_screenshot, daw_stop.
import { existsSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";

const repo = resolve(import.meta.dir, "..", "..");
const exe = process.env.DAW_EXE ?? join(repo, "Builds", process.platform === "win32" ? "Redwing.exe" : "Redwing");
// Redwing writes api.json (port and secret) next to its settings
const settingsDir = process.env.DAW_SETTINGS_DIR ?? join((process.platform === "win32" ? process.env.APPDATA : process.env.HOME) ?? "", "Redwing");
const infoFile = join(settingsDir, "api.json");

type Info = { port: number; token: string; pid: number };

function readInfo(): Info | null {
  try {
    return existsSync(infoFile) ? (JSON.parse(readFileSync(infoFile, "utf8")) as Info) : null;
  } catch {
    return null;
  }
}

async function ping(info: Info): Promise<boolean> {
  try {
    const r = await fetch(`http://127.0.0.1:${info.port}/ping`, { signal: AbortSignal.timeout(2000) });
    return r.ok;
  } catch {
    return false;
  }
}

class NotRunning extends Error {}

async function call(method: string, params: unknown = {}): Promise<any> {
  const info = readInfo();
  if (!info || !(await ping(info))) throw new NotRunning("Redwing is not running with the remote control. Use daw_start.");
  const r = await fetch(`http://127.0.0.1:${info.port}/call`, {
    method: "POST",
    headers: { Authorization: `Bearer ${info.token}`, "Content-Type": "application/json" },
    body: JSON.stringify({ method, params }),
    signal: AbortSignal.timeout(35 * 60 * 1000), // a render or a stem separation can take long
  });
  const body = (await r.json()) as { ok: boolean; result?: unknown; error?: string; messages?: string[] };
  if (!body.ok) throw new Error(body.error ?? "failed");
  return body;
}

async function start(): Promise<string> {
  const info = readInfo();
  if (info && (await ping(info))) return `Redwing is already running (port ${info.port}).`;
  if (!existsSync(exe)) throw new Error(`Cannot find ${exe}. Build Redwing first (see CLAUDE.md).`);
  const proc = Bun.spawn([exe, "--api"], { stdio: ["ignore", "ignore", "ignore"] });
  proc.unref();
  for (let i = 0; i < 60; i++) {
    await Bun.sleep(500);
    const now = readInfo();
    if (now && now.pid === proc.pid && (await ping(now))) return `Redwing started (port ${now.port}).`;
  }
  throw new Error("Redwing did not open the remote control in 30 seconds.");
}

type Content = { type: "text"; text: string } | { type: "image"; data: string; mimeType: string };

const tools = [
  {
    name: "daw_start",
    description: "Starts Redwing with the remote control on (does nothing if it already runs). It opens the last session; open another with session.open.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "daw_methods",
    description:
      "Lists the Redwing remote-control methods with their parameters. Call this first to see what Redwing can do; filter narrows by name (e.g. 'clip', 'plugin', 'midi').",
    inputSchema: { type: "object", properties: { filter: { type: "string" } } },
  },
  {
    name: "daw_call",
    description:
      "Calls one Redwing method, e.g. method 'track.add' with params {name:'Vocals'}. Times are seconds, levels dB, plugin parameters 0..1. Tracks are named by id, exact name, 'master' or index. Returns the result as JSON plus any messages the app showed.",
    inputSchema: {
      type: "object",
      properties: { method: { type: "string" }, params: { type: "object", description: "The method's parameters" } },
      required: ["method"],
    },
  },
  {
    name: "daw_screenshot",
    description: "A picture of the Redwing window.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "daw_stop",
    description: "Saves and closes Redwing.",
    inputSchema: { type: "object", properties: {} },
  },
];

async function runTool(name: string, args: any): Promise<Content[]> {
  switch (name) {
    case "daw_start":
      return [{ type: "text", text: await start() }];
    case "daw_methods": {
      const r = await call("api.methods", args?.filter ? { filter: args.filter } : {});
      return [{ type: "text", text: (r.result as { method: string; doc: string }[]).map((m) => `${m.method} — ${m.doc}`).join("\n") }];
    }
    case "daw_call": {
      if (typeof args?.method !== "string") throw new Error("method is required");
      const r = await call(args.method, args.params ?? {});
      const text = JSON.stringify(r.result);
      return [{ type: "text", text: r.messages?.length ? `${text}\nmessages: ${r.messages.join(" | ")}` : text }];
    }
    case "daw_screenshot": {
      const r = await call("ui.screenshot", {});
      const bytes = readFileSync(r.result.file);
      return [{ type: "image", data: bytes.toString("base64"), mimeType: "image/png" }];
    }
    case "daw_stop":
      await call("app.quit", {});
      return [{ type: "text", text: "Redwing is closing." }];
    default:
      throw new Error(`Unknown tool ${name}`);
  }
}

function send(message: unknown) {
  process.stdout.write(JSON.stringify(message) + "\n");
}

async function handle(msg: any) {
  const { id, method, params } = msg;
  if (method === undefined) return; // a response to us: none expected
  if (id === undefined) return; // a notification (initialized, cancelled, ...)
  try {
    if (method === "initialize") {
      send({
        jsonrpc: "2.0",
        id,
        result: {
          protocolVersion: params?.protocolVersion ?? "2024-11-05",
          capabilities: { tools: {} },
          serverInfo: { name: "redwing", version: "1.0.0" },
        },
      });
    } else if (method === "tools/list") {
      send({ jsonrpc: "2.0", id, result: { tools } });
    } else if (method === "tools/call") {
      try {
        const content = await runTool(params.name, params.arguments);
        send({ jsonrpc: "2.0", id, result: { content } });
      } catch (e) {
        send({ jsonrpc: "2.0", id, result: { content: [{ type: "text", text: (e as Error).message }], isError: true } });
      }
    } else if (method === "ping") {
      send({ jsonrpc: "2.0", id, result: {} });
    } else {
      send({ jsonrpc: "2.0", id, error: { code: -32601, message: `Method not found: ${method}` } });
    }
  } catch (e) {
    send({ jsonrpc: "2.0", id, error: { code: -32603, message: (e as Error).message } });
  }
}

let buffer = "";
const decoder = new TextDecoder();
for await (const chunk of Bun.stdin.stream()) {
  buffer += decoder.decode(chunk, { stream: true });
  let newline: number;
  while ((newline = buffer.indexOf("\n")) >= 0) {
    const line = buffer.slice(0, newline).trim();
    buffer = buffer.slice(newline + 1);
    if (line) void handle(JSON.parse(line)); // handle() reports its own errors
  }
}
