"""One tool of the "blender" MCP server: blender-mcp.sh's call.

For a session whose Claude Code didn't load .mcp.json. The scene stays in
Blender, not in the server, so a server of its own for each call is enough.
"""

import asyncio
import base64
import json
import os
import sys
import tempfile

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import get_default_environment, stdio_client


async def main() -> int:
    server = StdioServerParameters(
        command=sys.executable,
        args=["-c", "import blmcp; raise SystemExit(blmcp.main())"],
        env=get_default_environment()
        | {name: value for name, value in os.environ.items() if name.startswith("BLENDER_")},
    )
    name, words = (sys.argv + [""] * 2)[1:3]
    async with stdio_client(server) as (read, write), ClientSession(read, write) as session:
        await session.initialize()
        if not name:
            for tool in (await session.list_tools()).tools:
                print(f"{tool.name}({', '.join(tool.inputSchema.get('properties', {}))})")
            return 0
        # - is the JSON on stdin: a script in it is long.
        text = sys.stdin.read() if words == "-" else words
        answer = await session.call_tool(name, json.loads(text or "{}"))
        for part in answer.content:
            if part.type == "text":
                print(part.text)
            elif part.type == "image":
                with tempfile.NamedTemporaryFile(suffix=".png", delete=False) as file:
                    file.write(base64.b64decode(part.data))
                print(file.name)
        return int(answer.isError or False)


if __name__ == "__main__":
    raise SystemExit(asyncio.run(main()))
