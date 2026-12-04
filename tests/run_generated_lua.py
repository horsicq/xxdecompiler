"""Execute generated source with an optional, build-local Lupa installation."""
import argparse
import importlib
import pathlib
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument("--generator", required=True)
parser.add_argument("--tool-path", required=True)
parser.add_argument("--output-dir", required=True)
parser.add_argument("--module", choices=("lua54", "luajit21"), default="lua54")
args = parser.parse_args()
output = pathlib.Path(args.output_dir)
output.mkdir(parents=True, exist_ok=True)
source = output / (args.module + ".lua")
subprocess.run([args.generator, "--emit-luajit" if args.module == "luajit21" else "--emit-lua", str(source)], check=True, timeout=30)
sys.path.insert(0, args.tool_path)
runtime = importlib.import_module("lupa." + args.module).LuaRuntime()
runtime.execute(source.read_text(encoding="utf-8"), name=str(source))
print(args.module + " generated source behavior passed")
