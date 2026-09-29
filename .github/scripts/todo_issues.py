"""Synchronize tracked C/C++ and assembly TODO comments with GitHub issues."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
from urllib.error import HTTPError
from urllib.parse import quote
from urllib.request import Request, urlopen


EXTENSIONS = {".c", ".h", ".cpp", ".hpp", ".cc", ".s", ".asm", ".inc"}
# Consume literals before looking for comments, so strings are not TODOs.
C_TOKENS = re.compile(
    r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|'
    r'/\*[\s\S]*?\*/|//[^\n]*(?:\n[ \t]*//[^\n]*)*'
)
ASM_TOKENS = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|;[^\n]*')
TODO = re.compile(r"\bTODO:")
MARKER = re.compile(r"<!-- shards-todo:v1:([0-9a-f]{64}) -->\s*$")


def extract_todos(source, assembly=False):
    """Yield (line, text), retaining multiline comment descriptions."""
    tokens = ASM_TOKENS if assembly else C_TOKENS
    for token in tokens.finditer(source):
        comment = token.group()
        if assembly:
            if not comment.startswith(";"):
                continue
        elif not comment.startswith(("//", "/*")):
            continue
        matches = list(TODO.finditer(comment))
        for index, match in enumerate(matches):
            end = matches[index + 1].start() if index + 1 < len(matches) else len(comment)
            text = comment[match.end():end]
            if comment.startswith("/*"):
                text = re.sub(r"\*/$", "", text)
                text = re.sub(r"(?m)^[ \t]*\*+[ \t]?", "", text)
            elif comment.startswith("//"):
                text = re.sub(r"(?m)^[ \t]*//[ \t]?", "", text)
            text = "\n".join(line.rstrip() for line in text.splitlines()).strip()
            line = source.count("\n", 0, token.start() + match.start()) + 1
            yield line, text


def scan():
    paths = subprocess.check_output(["git", "ls-files", "-z", "--", "src"]).decode().split("\0")
    todos = {}
    occurrences = Counter()
    for name in sorted(filter(None, paths)):
        path = Path(name)
        if path.suffix.lower() not in EXTENSIONS or path.is_symlink():
            continue
        for line, text in extract_todos(path.read_text(), path.suffix.lower() in {".asm", ".s", ".inc"}):
            # Ignore line-number and wrapping changes, but retain duplicate occurrences.
            identity = name + "\0" + " ".join(text.split())
            occurrences[identity] += 1
            key = hashlib.sha256(f"{identity}\0{occurrences[identity]}".encode()).hexdigest()
            todos[key] = {"path": name, "line": line, "text": text}
    return todos


class GitHub:
    def __init__(self):
        self.base = os.environ.get("GITHUB_API_URL", "https://api.github.com")
        self.repo = os.environ["GITHUB_REPOSITORY"]
        self.token = os.environ["GITHUB_TOKEN"]

    def request(self, method, endpoint, data=None):
        request = Request(
            f"{self.base}/repos/{self.repo}/{endpoint}",
            data=json.dumps(data).encode() if data is not None else None,
            headers={
                "Authorization": f"Bearer {self.token}",
                "Accept": "application/vnd.github+json",
                "Content-Type": "application/json",
                "X-GitHub-Api-Version": "2022-11-28",
            },
            method=method,
        )
        with urlopen(request, timeout=60) as response:
            return json.load(response)

    def issues(self):
        page = 1
        while True:
            issues = self.request("GET", f"issues?state=all&per_page=100&page={page}")
            yield from (issue for issue in issues if "pull_request" not in issue)
            if len(issues) < 100:
                break
            page += 1

    def ensure_label(self):
        try:
            self.request("GET", "labels/todo")
        except HTTPError as error:
            if error.code != 404:
                raise
            self.request("POST", "labels", {
                "name": "todo", "color": "fbca04", "description": "TODO comments in source code"
            })


def sync(api, todos, source_url):
    # Complete discovery before performing any mutations.
    managed = {}
    for issue in api.issues():
        marker = MARKER.search(issue.get("body") or "")
        if marker:
            managed.setdefault(marker.group(1), []).append(issue)
    api.ensure_label()
    for key, todo in todos.items():
        marker = f"<!-- shards-todo:v1:{key} -->"
        title = "TODO: " + (" ".join(todo["text"].split()) or "Unspecified task")
        body = (
            f'{todo["text"]}\n\n'
            f'Source: [{todo["path"]}:{todo["line"]}]'
            f'({source_url}/{quote(todo["path"], safe="/")}#L{todo["line"]})'
            f"\n\n{marker}"
        )
        existing = managed.get(key, [])
        if not existing:
            api.request("POST", "issues", {"title": title[:256], "body": body, "labels": ["todo"]})
            continue
        # Prefer the oldest issue if an interrupted run ever produced duplicates.
        issue = min(existing, key=lambda item: item["number"])
        changes = {}
        if issue["title"] != title[:256]:
            changes["title"] = title[:256]
        if issue["body"] != body:
            changes["body"] = body
        if issue["state"] != "open":
            changes.update(state="open", state_reason="reopened")
        if changes:
            api.request("PATCH", f'issues/{issue["number"]}', changes)
        if "todo" not in [label["name"] for label in issue["labels"]]:
            api.request("POST", f'issues/{issue["number"]}/labels', {"labels": ["todo"]})
        managed[key] = [duplicate for duplicate in existing if duplicate is not issue]
    # Never close a manually created issue just because it has the todo label.
    for issues in managed.values():
        for issue in issues:
            if issue["state"] == "open":
                api.request("PATCH", f'issues/{issue["number"]}', {
                    "state": "closed", "state_reason": "completed"
                })


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", action="store_true", help="Print TODOs without accessing GitHub")
    args = parser.parse_args()
    todos = scan()
    if args.dry_run:
        print(json.dumps(list(todos.values()), indent=2))
        return
    api = GitHub()
    sha = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    server = os.environ.get("GITHUB_SERVER_URL", "https://github.com")
    sync(api, todos, f"{server}/{api.repo}/blob/{sha}")
    print(f"Synced {len(todos)} TODO comments.")


if __name__ == "__main__":
    main()
