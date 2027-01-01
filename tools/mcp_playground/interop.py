"""Run once per isolated environment against the same running playground:

    python tools/mcp_playground/interop.py http://127.0.0.1:8000/mcp

Use mcp==1.26.0 for initialize and mcp==2.4.1 for server/discover.
The modern check rejects automatic fallback to the legacy handshake.
"""

import argparse
import asyncio
import json
from importlib.metadata import version


TOOL = "calculate_statistics"


async def check_tools(client, *, modern):
    listing = await client.list_tools()
    names = [tool.name for tool in listing.tools]
    print(f"tools/list -> {', '.join(names)}")
    if TOOL not in names:
        raise RuntimeError(f"tools/list did not advertise {TOOL}")

    tool = next(item for item in listing.tools if item.name == TOOL)
    schema = tool.input_schema if modern else tool.inputSchema
    if schema['properties']['numbers']['items']['type'] != 'number':
        raise RuntimeError(f'Unexpected statistics schema: {schema}')
    print(f'{TOOL} inputSchema: {json.dumps(schema, sort_keys=True)}')
    arguments = {"numbers": [2, 4, 6]}
    print(f"tools/call {TOOL} {json.dumps(arguments)}")
    result = await client.call_tool(TOOL, arguments=arguments)
    failed = result.is_error if modern else result.isError
    if failed:
        raise RuntimeError(f"{TOOL} failed: {result.content}")
    data = result.structured_content if modern else result.structuredContent
    if not isinstance(data, dict) or data.get("mean") != 4:
        raise RuntimeError(f"Expected structuredContent.mean=4, got structuredContent={data!r}")
    print(f"tools/call -> structuredContent.mean={data['mean']}")


async def legacy(url):
    from mcp import ClientSession
    from mcp.client.streamable_http import streamable_http_client

    async with streamable_http_client(url) as (read, write, _):
        async with ClientSession(read, write) as session:
            info = await session.initialize()
            print(f"initialize -> {info.protocolVersion} ({info.serverInfo.name}); notifications/initialized")
            if info.capabilities.tools is None:
                raise RuntimeError("initialize did not advertise tools")
            await check_tools(session, modern=False)


async def modern(url):
    from mcp import Client

    # Pinning mode to a version would skip the discovery request entirely.
    async with Client(url, mode="auto") as client:
        discovery = client.session.discover_result
        if discovery is None or client.protocol_version != "2026-07-28":
            raise RuntimeError(f"Expected modern server/discover, negotiated {client.protocol_version}")
        print(f"server/discover -> {client.protocol_version}; supportedVersions={discovery.supported_versions}")
        if discovery.capabilities.tools is None:
            raise RuntimeError("server/discover did not advertise tools")
        await check_tools(client, modern=True)


def main():
    parser = argparse.ArgumentParser(description="Check MCP discovery and calculate_statistics over Streamable HTTP.")
    parser.add_argument("url", help="Full MCP endpoint URL, including the path")
    args = parser.parse_args()
    sdk = version("mcp")
    checks = {"1.26.0": legacy, "2.4.1": modern}
    if sdk not in checks:
        parser.error(f"Found mcp=={sdk}; use mcp==1.26.0 or mcp==2.4.1")
    check = checks[sdk]
    print(f"mcp=={sdk} ({check.__name__}) {args.url}", flush=True)
    asyncio.run(asyncio.wait_for(check(args.url), timeout=30))
    print("PASS")


if __name__ == "__main__":
    main()
