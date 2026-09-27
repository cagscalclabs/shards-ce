#!/usr/env python
# Script to generate CEdev-aware compile_commands.json for use with clangd in IDEs such as vscode.
import os, sys, json


def walk(path: str):
    for root, dirs, files in os.walk(path):
        for f in files:
            yield os.path.abspath(os.path.join(root, f))


def generate_cc_json(cedev_path: str, base_path: str = "", source_path: str = "src") -> dict:
    here = os.path.dirname(__file__)
    if not os.path.isabs(base_path):
        base_path = os.path.join(here, base_path)
    if not os.path.isabs(cedev_path):
        cedev_path = os.path.join(here, cedev_path)
    if not os.path.isabs(source_path):
        source_path = os.path.join(base_path, source_path)
    
    o = []
    files = list(walk(source_path))
    for fname in files:
        o.append({
            "directory": base_path,
            "file": fname,
            "command": f"{os.path.join(cedev_path, 'bin', 'ez80-clang')} -nostdinc -nostdinc++ -D__INT24_TYPE__=int \"-D__UINT24_TYPE__=unsigned int\" -c {fname} -I{os.path.join(cedev_path, 'include')}"
        })

    incl_path = os.path.join(cedev_path, "include")
    includes = list(walk(incl_path))
    for include in includes:
        o.append({
            "directory": incl_path,
            "file": include,
            "command": f"{os.path.join(cedev_path, 'bin', 'ez80-clang')} -nostdinc -nostdinc++ -D__INT24_TYPE__=int  \"-D__UINT24_TYPE__=unsigned int\" -c {fname}  -I{os.path.join(cedev_path, 'include')} -I{os.path.dirname(include)}"
        })
    
    return o

def show_help():
    print(f"""
Usage: {sys.argv[0]} [-t|--toolchain /path/to/cedev] [-b|--base /path/to/project] [-s|--src /path/to/source] [-o|--output /path/to/compile_commands.json]

Note that only --toolchain is strictly required, others are optional overrides.
If CEDEV environment variable is set, --toolchain defaults to it.
""")

# returns cedev path, base path, source path, output path
def parse_args() -> tuple(str,str,str,str):
    cedev_path = os.getenv("CEDEV")
    base_path = ""
    source_path = "src"
    output_path = "compile_commands.json"
    if len(sys.argv) > 1:
        for i in range(1, len(sys.argv)):
            if i+1 < len(sys.argv):
                if sys.argv[i] in ("-t", "--toolchain"):
                    cedev_path = sys.argv[i+1]
                if sys.argv[i] in ("-b", "--base"):
                    base_path = sys.argv[i+1]
                if sys.argv[i] in ("-s", "--src"):
                    source_path = sys.argv[i+1]
                if sys.argv[i] in ("-o", "--output"):
                    output_path = sys.argv[i+1]

    return cedev_path, base_path, source_path, output_path

if __name__ == "__main__":
    argc = len(sys.argv)

    if argc >= 2 and "--help" in sys.argv or argc == 2 and sys.argv[1] == "-h":
        show_help()
        exit(0)

    cedev_path, base_path, source_path, output_path = parse_args()

    if cedev_path is None:
        print("Could not determine CEdev path! Please set environment variable CEDEV or pass it as an argument to this script.")
        show_help()
        exit(0)

    data = generate_cc_json(cedev_path, base_path, source_path)
    with open(output_path, "w") as f:
        json.dump(data, f, indent='\t')

