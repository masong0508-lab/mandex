"""Embed the engine and adapter so the game can be opened directly from disk."""
import base64
import sys
from pathlib import Path

template, script, engine, output = map(Path, sys.argv[1:])
html = template.read_text(encoding="utf-8")
html = html.replace("__WASM_BASE64__", base64.b64encode(engine.read_bytes()).decode("ascii"))
html = html.replace("__GAME_SCRIPT__", script.read_text(encoding="utf-8"))
output.write_text(html, encoding="utf-8")
