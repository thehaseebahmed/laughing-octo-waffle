// Orlok's own Pi extension, loaded with `-e` into the chat's Pi when the model may use tools. Before every tool call,
// calls from codemode scripts included, it asks Orlok with Pi's `select` dialog and lets the call run only when the
// answer is "Allow". It decides nothing itself, and it fails closed: any other answer, a cancelled dialog or no Orlok
// blocks the call. A blocked call is an answer that the model reads.
//
// The dialog's title is JSON in a fixed form, so that Orlok reads the tool's full name and never guesses it:
// {"orlok_tool": {"name": "mcp__adder__add", "input": {...}}}

// Codemode runs a script in a sandbox with no file system or network, and tool_search only lists tools. Each tool that
// either of them reaches is asked about on its own.
const UNASKED = new Set(["codemode", "tool_search"]);

export default function (pi) {
  pi.on("tool_call", async (event, ctx) => {
    if (UNASKED.has(event.toolName)) return undefined;
    let answer;
    try {
      const title = JSON.stringify({ orlok_tool: { name: event.toolName, input: event.input ?? {} } });
      answer = await ctx.ui.select(title, ["Allow", "Decline"]);
    } catch (_err) {
      answer = undefined;
    }
    if (answer === "Allow") return undefined;
    return { block: true, reason: "The person did not allow this tool call." };
  });
}
