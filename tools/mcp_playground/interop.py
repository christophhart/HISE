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


async def check_tools(client, args, *, modern):
    instance = args.instance
    await probe(client, instance, modern=modern)
    if instance and args.wait_for_owner:
        print('Ready for replacement', flush=True)
        if await asyncio.to_thread(input) != 'resume':
            raise RuntimeError('Expected replacement signal')
        await probe(client, instance, modern=modern)
        print('Same client after replacement: PASS')


async def probe(client, instance, *, modern):
    resources = await client.list_resources()
    pages = {str(item.uri): item for item in resources.resources}
    uri = 'hise://playground/synth/presets'
    if len(pages) != 4 or uri not in pages or 'hise://playground/synth/sequencer' not in pages:
        raise RuntimeError(f'Unexpected documentation: {pages}')
    page = await client.read_resource(pages[uri].uri)
    if 'Dark Fantasy' not in page.contents[0].text:
        raise RuntimeError(f'Missing preset reference: {page}')
    print('Synth resource discovery and read: PASS')
    listing = await client.list_tools()
    names = [tool.name for tool in listing.tools]
    print(f"tools/list -> {', '.join(names)}")
    if instance:
        target, plugin = instance
        if sorted(names) != ['get_plugin_info', 'list_instances']:
            raise RuntimeError(f'Unexpected mounted tools: {names}')
        for name, args in [('list_instances', {}), ('get_plugin_info', {'instanceId': target})]:
            result = await client.call_tool(name, arguments=args)
            failed = result.is_error if modern else result.isError
            data = result.structured_content if modern else result.structuredContent
            if failed or not isinstance(data, dict):
                raise RuntimeError(f'{name} failed: {result.content}')
            if name == 'list_instances':
                if not any(row['instanceId'] == target and row['plugin'] == plugin for row in data['instances']):
                    raise RuntimeError(f'Missing {target}: {data}')
            elif data != {'instanceId': target, 'plugin': plugin}:
                raise RuntimeError(f'Wrong target: {data}')
            print(f'{name} -> {data}')
        return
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


async def legacy(url, args):
    from mcp import ClientSession
    from mcp.client.streamable_http import streamable_http_client

    async with streamable_http_client(url) as (read, write, _):
        async with ClientSession(read, write) as session:
            info = await session.initialize()
            print(f"initialize -> {info.protocolVersion} ({info.serverInfo.name}); notifications/initialized")
            if info.capabilities.tools is None:
                raise RuntimeError("initialize did not advertise tools")
            await check_tools(session, args, modern=False)


async def modern(url, args):
    from mcp import Client

    # Pinning mode to a version would skip the discovery request entirely.
    async with Client(url, mode="auto") as client:
        discovery = client.session.discover_result
        if discovery is None or client.protocol_version != "2026-07-28":
            raise RuntimeError(f"Expected modern server/discover, negotiated {client.protocol_version}")
        print(f"server/discover -> {client.protocol_version}; supportedVersions={discovery.supported_versions}")
        if discovery.capabilities.tools is None:
            raise RuntimeError("server/discover did not advertise tools")
        await check_tools(client, args, modern=True)


def main():
    parser = argparse.ArgumentParser(description="Check MCP discovery and calculate_statistics over Streamable HTTP.")
    parser.add_argument("url", help="Full MCP endpoint URL, including the path")
    parser.add_argument('--instance', nargs=2, metavar=('UUID', 'PLUGIN'), help='Check a mounted plugin instead')
    parser.add_argument('--wait-for-owner', action='store_true', help='Repeat on same client after stdin resume')
    args = parser.parse_args()
    sdk = version("mcp")
    checks = {"1.26.0": legacy, "2.4.1": modern}
    if sdk not in checks:
        parser.error(f"Found mcp=={sdk}; use mcp==1.26.0 or mcp==2.4.1")
    check = checks[sdk]
    print(f"mcp=={sdk} ({check.__name__}) {args.url}", flush=True)
    asyncio.run(asyncio.wait_for(check(args.url, args), timeout=30))
    print("PASS")


if __name__ == "__main__":
    main()
