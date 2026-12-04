#!/usr/bin/env python3
"""A stand-in for cutefish-computer-use in the tests: answers MCP and logs each tool call."""
import json, os, sys
log = open(os.environ["FAKE_CU_LOG"], "a")
for line in sys.stdin:
    m = json.loads(line)
    if "id" not in m:
        continue
    if m["method"] == "initialize":
        result = {"protocolVersion": "2025-06-18", "capabilities": {"tools": {}}, "serverInfo": {"name": "fake"}}
    else:
        name, args = m["params"]["name"], m["params"]["arguments"]
        log.write(json.dumps([name, args]) + "\n"); log.flush()
        if name == "screenshot":
            data = "iVBORw0KGgo="
            if os.environ.get("FAKE_CU_IMAGE"):
                import base64
                data = base64.b64encode(open(os.environ["FAKE_CU_IMAGE"], "rb").read()).decode()
            result = {"content": [{"type": "image", "mimeType": "image/png", "data": data}]}
        elif name == "press_keys" and args["keys"] == "nope":
            result = {"content": [{"type": "text", "text": "No such key."}], "isError": True}
        else:
            result = {"content": [{"type": "text", "text": "Done."}]}
    print(json.dumps({"jsonrpc": "2.0", "id": m["id"], "result": result}), flush=True)
