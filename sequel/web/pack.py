"""Embed the engine and adapter so the game can be opened directly from disk."""
import base64
import sys
from pathlib import Path


def source(name):
    return template.with_name(name).read_text(encoding="utf-8")


template, script, engine, output = map(Path, sys.argv[1:])
html = template.read_text(encoding="utf-8")
html = html.replace("__WASM_BASE64__", base64.b64encode(engine.read_bytes()).decode("ascii"))
html = html.replace("__SALVAGE_CSS__", source("salvage.css"))
html = html.replace("__SALVAGE_HTML__", source("salvage.html"))
modules = ["salvage.js", "market_art.js", "market_gl.js", "midnight.js"]
code = "\n".join(source(name) for name in modules)
html = html.replace("__GAME_SCRIPT__", script.read_text(encoding="utf-8").replace("/* SALVAGE */", code))
output.write_text(html, encoding="utf-8")
