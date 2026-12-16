import { useState, useRef, useEffect, useLayoutEffect } from "react";
import Markdown from "react-markdown";
import remarkGfm from "remark-gfm";
import remarkMath from "remark-math";
import rehypeKatex from "rehype-katex";
import "katex/dist/katex.min.css";
import { execute, probe, type Bench, type Call } from "@/utils/benchTools";
import "./chat.css";
import { Sparkles, ArrowUpRight, X, ArrowUp, KeyRound } from "lucide-react";

type Props = {
  data: import("@/utils/opamp").Series[];
  open: boolean;
  close: () => void;
  state: Bench;
  ready: boolean;
  readings: Record<string, unknown>;
  apply: (next: Bench) => void;
};
type Entry = {
  role: "user" | "assistant" | "action" | "error";
  content: string;
  local?: boolean;
};
const help = `**Local controls** · No key required

- \`/read\` — scope measurements
- \`/set circuit=inv rf=50 rin=10\`
- \`/set engine=spice temp=85\`
- \`/set view=Bode\`
- \`/set noise=resample\`
- \`/reset\` — restore defaults

Use the same units as the panel. With a key, ask in plain language or request a comparison table.`;
function snapshot({ state, readings }: Props) {
  return { ...state, readings };
}
function same(a: Bench, b: Bench) {
  return JSON.stringify(a) === JSON.stringify(b);
}
function changes(a: Bench, b: Bench) {
  const flat = ({ p, ...rest }: Bench) => ({ ...p, ...rest });
  const before = flat(a);
  return Object.entries(flat(b))
    .filter(([k, v]) => before[k as keyof typeof before] !== v)
    .map(([k, v]) => k + " → " + v)
    .join(" · ");
}
function read(props: Props) {
  const m = props.readings.measurements;
  return m
    ? "| Reading | Value |\n|---|---:|\n" +
        Object.entries(m)
          .map(([k, v]) => "| " + k + " | " + v + " |")
          .join("\n")
    : String(props.readings.error);
}
function localCommand(command: string, state: Bench) {
  if (command === "/reset") return execute(state, "reset", {});
  if (!command.startsWith("/set "))
    throw Error("Use /help for available commands.");
  const args = Object.fromEntries(
    command
      .slice(5)
      .trim()
      .split(/\s+(?=\w+=)/)
      .map((pair) => {
        const [key, value] = pair.split("=");
        if (!key || !value) throw Error("Use /set key=value");
        return [key, Number.isFinite(Number(value)) ? Number(value) : value];
      }),
  );
  return execute(state, "configure", args);
}

export default function Assistant(props: Props) {
  const { open, close, ready, apply } = props;
  const latest = useRef(props);
  useLayoutEffect(() => {
    latest.current = props;
  });
  const [messages, setMessages] = useState<Entry[]>([]);
  const [draft, write] = useState("");
  const [key, setKey] = useState("");
  const [configured, configure] = useState(false);
  const [busy, status] = useState("");
  const [undo, remember] = useState<Bench>();
  const controller = useRef<AbortController | null>(null);
  const end = useRef<HTMLDivElement>(null);
  useEffect(() => () => controller.current?.abort(), []);
  useEffect(() => {
    if (open)
      fetch("/api/chat")
        .then((r) => r.json())
        .then((r) => configure(!!r.configured))
        .catch(() => configure(false));
  }, [open]);
  useEffect(() => {
    if (open && end.current) end.current.scrollTop = end.current.scrollHeight;
  }, [messages, busy, open]);
  function append(entry: Entry) {
    setMessages((old) => [...old.slice(-59), entry]);
  }
  function stop() {
    controller.current?.abort();
    controller.current = null;
    status("");
  }

  async function send(text: string) {
    const content = text.trim();
    if (!content || busy || !ready) return;
    const local = content.startsWith("/");
    if (!local && !key.trim() && !configured) {
      append({
        role: "error",
        content: "Add a key under Connection or try /help.",
      });
      return;
    }
    if (/\bsk-[a-zA-Z0-9_-]{12,}/.test(content)) {
      append({
        role: "error",
        content: "Use the password field in Connection for API keys.",
      });
      return;
    }
    const user: Entry = { role: "user", content, local };
    append(user);
    write("");
    const request = new AbortController();
    controller.current = request;
    let expected = props.state;
    const original = expected;
    const signal = request.signal;
    function guard() {
      signal.throwIfAborted();
      if (!same(expected, latest.current.state))
        throw Error(
          "Bench changed during the request. Stopped to preserve your edits.",
        );
    }
    async function update(next: Bench) {
      guard();
      if (same(expected, next)) return;
      remember(original);
      append({ role: "action", content: changes(expected, next) });
      expected = next;
      apply(next);
      status("Acquiring measurements…");
      // Wait for the controlled React inputs and the worker for this exact deck.
      for (let i = 0; i < 400; i++) {
        await new Promise((resolve) => setTimeout(resolve, 50));
        signal.throwIfAborted();
        if (same(expected, latest.current.state) && latest.current.ready)
          return;
      }
      throw Error("Acquisition changed or timed out.");
    }
    try {
      if (local) {
        if (!["/help", "/read"].includes(content))
          await update(localCommand(content, expected));
        append({
          role: "assistant",
          local: true,
          content: content === "/help" ? help : read(latest.current),
        });
        return;
      }
      const history = [...messages, user]
        .filter((m) => !m.local && ["user", "assistant"].includes(m.role))
        .slice(-12)
        .map(({ role, content }) => ({
          role,
          content: content.slice(0, 4000),
        }));
      const rounds: { calls: Call[]; result: unknown }[] = [];
      while (rounds.length <= 3) {
        status("Waiting for DeepSeek…");
        const response = await fetch("/api/chat", {
          method: "POST",
          headers: {
            "Content-Type": "application/json",
            ...(key.trim() ? { "x-deepseek-key": key.trim() } : {}),
          },
          body: JSON.stringify({ history, context: snapshot(props), rounds }),
          signal,
        });
        const body = await response.json();
        guard();
        if (!response.ok) throw Error(body.error || "Chat unavailable");
        if (body.text) {
          append({ role: "assistant", content: body.text });
          return;
        }
        const calls: Call[] = body.calls;
        if (!calls?.length || rounds.length === 3)
          throw Error("Tool call limit reached");
        let next = expected;
        const coordinates: number[] = [];
        try {
          for (const call of calls) {
            const args = JSON.parse(call.function.arguments);
            next = execute(next, call.function.name, args);
            if (call.function.name === "measure" && typeof args.x === "number")
              coordinates.push(args.x);
          }
        } catch (e) {
          rounds.push({ calls, result: { rejected: String(e) } });
          continue;
        }
        await update(next);
        rounds.push({
          calls,
          result: {
            ...snapshot(latest.current),
            probes: latest.current.readings.error
              ? []
              : coordinates.map((x) => probe(latest.current.data, x)),
          },
        });
      }
    } catch (e) {
      if (!signal.aborted)
        append({
          role: "error",
          content: e instanceof Error ? e.message : "Chat request failed.",
        });
    } finally {
      if (controller.current === request) stop();
    }
  }

  return (
    <div id="assistant" hidden={!open} className="assistant">
      <div className="chatHead">
        <b>
          <Sparkles /> DeepSeek
        </b>
        <button disabled={!!busy} onClick={() => setMessages([])}>
          Clear
        </button>
        <button
          disabled={!!busy || !undo}
          onClick={() => {
            if (undo) {
              apply(undo);
              remember(undefined);
              append({
                role: "action",
                content: "Restored previous settings.",
              });
            }
          }}
        >
          Undo
        </button>
        <button
          aria-label="Close chat"
          onClick={() => {
            stop();
            close();
          }}
        >
          <X />
        </button>
      </div>
      <details>
        <summary>
          <KeyRound /> Connection ·{" "}
          {key.trim()
            ? "Session key"
            : configured
              ? "Server key"
              : "Local commands"}
        </summary>
        <label>
          DeepSeek API key
          <input
            type="password"
            autoComplete="off"
            placeholder="sk-…"
            value={key}
            onChange={(e) => setKey(e.target.value)}
          />
        </label>
        <p>
          Optional key held in this tab’s memory and forwarded through the app
          server. Clear the field to forget it. Use a trusted server.
        </p>
        <a
          href="https://platform.deepseek.com/api_keys"
          target="_blank"
          rel="noreferrer"
        >
          Manage DeepSeek keys ↗
        </a>
      </details>
      <div className="thread" role="log" ref={end}>
        {!messages.length && (
          <>
            <div className="chatMark">
              <Sparkles size={24} />
            </div>
            <h3>What should we test?</h3>
            <p>
              Ask about this trace, change the circuit or compare measurements.
            </p>
            {[
              "Set gain to 10 and show the Bode plot",
              "Compare output offset at 25 and 85 °C in a table",
              "Explain these readings",
              "/read",
              "/help",
            ].map((q) => (
              <button
                type="button"
                className="suggestion"
                key={q}
                onClick={() => write(q)}
              >
                {q}
                <ArrowUpRight />
              </button>
            ))}
          </>
        )}
        {messages.map((m, i) => (
          <div
            key={i}
            className={"bubble " + (m.role === "assistant" ? "reply" : m.role)}
          >
            <small>
              {
                {
                  assistant: m.local ? "LOCAL" : "DEEPSEEK",
                  user: "YOU",
                  action: "BENCH",
                  error: "NOTICE",
                }[m.role]
              }
            </small>
            {m.role === "assistant" ? (
              <Markdown
                skipHtml
                remarkPlugins={[remarkGfm, remarkMath]}
                rehypePlugins={[
                  [rehypeKatex, { trust: false, maxSize: 10, maxExpand: 300 }],
                ]}
                components={{
                  img: () => null,
                  a: ({ children, href }) =>
                    /^https?:\/\//i.test(href ?? "") ? (
                      <a href={href} target="_blank" rel="noreferrer">
                        {children}
                      </a>
                    ) : (
                      <>{children}</>
                    ),
                }}
              >
                {m.content}
              </Markdown>
            ) : (
              <div>{m.content}</div>
            )}
          </div>
        ))}
        {busy && <p role="status">{busy}</p>}
      </div>
      <form
        onSubmit={(e) => {
          e.preventDefault();
          void send(draft);
        }}
      >
        <textarea
          aria-label="Ask DeepSeek"
          placeholder="Ask DeepSeek or type /help"
          rows={3}
          maxLength={4000}
          value={draft}
          onChange={(e) => write(e.target.value)}
          onKeyDown={(e) => {
            if (
              e.key === "Enter" &&
              !e.shiftKey &&
              !e.nativeEvent.isComposing
            ) {
              e.preventDefault();
              void send(draft);
            }
          }}
        />
        <div className="sendRow">
          <small>Simulator access only</small>
          {busy ? (
            <button type="button" onClick={stop}>
              Stop
            </button>
          ) : (
            <button disabled={!draft.trim() || !ready} type="submit">
              Send <ArrowUp />
            </button>
          )}
        </div>
        <p>
          Sending a prompt shares recent chat, settings and readings with
          DeepSeek and can change the simulation. Slash commands stay local.
        </p>
      </form>
    </div>
  );
}
