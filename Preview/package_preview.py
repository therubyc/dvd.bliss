import base64
import pathlib
import sys
import zlib

folder = pathlib.Path(__file__).parent
payload = base64.b64encode(zlib.compress(pathlib.Path(sys.argv[1]).read_bytes())[2:-4]).decode()
template = (folder / "index.html").read_text()
ui = (folder / "ui.js").read_text().replace(
    "const binary = bytes.buffer;",
    'const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate-raw"));\n'
    '        const binary = await new Response(stream).arrayBuffer();',
)
pathlib.Path(sys.argv[2]).write_text(
    template.replace("__WASM__", payload)
            .replace("__WORKLET__", (folder / "worklet.js").read_text())
            .replace("__UI__", ui),
    encoding="utf-8",
)
