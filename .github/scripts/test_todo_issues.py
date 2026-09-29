import copy
import unittest
from unittest.mock import patch

from todo_issues import extract_todos, scan, sync


class FakeGitHub:
    def __init__(self, issues=()):
        self.data = copy.deepcopy(list(issues))
        self.calls = []

    def issues(self):
        return copy.deepcopy(self.data)

    def ensure_label(self):
        pass

    def request(self, method, endpoint, data):
        self.calls.append((method, endpoint, data))
        if endpoint == "issues":
            self.data.append(dict(data, number=len(self.data) + 1, state="open",
                                  labels=[{"name": name} for name in data["labels"]]))
        else:
            issue = next(item for item in self.data if item["number"] == int(endpoint.split("/")[1]))
            issue.update(data)


class TodoTests(unittest.TestCase):
    def test_comments_not_literals(self):
        source = '''const char *s = "// TODO: not a task";
/* TODO: Save:
 * 1. player
 * 2. tree
 */
// TODO: another task
// continued here
'''
        self.assertEqual(list(extract_todos(source)), [
            (2, "Save:\n1. player\n2. tree"),
            (6, "another task\ncontinued here"),
        ])

    def test_multiple_and_assembly(self):
        self.assertEqual(list(extract_todos("/* TODO: first TODO: second */")),
                         [(1, "first"), (1, "second")])
        self.assertEqual(list(extract_todos('db "TODO: literal" ; TODO: real', True)),
                         [(1, "real")])

    def test_stable_identity_and_duplicates(self):
        with patch("todo_issues.subprocess.check_output", return_value=b"src/a.c\0"), \
             patch("todo_issues.Path.read_text", return_value="// TODO: task\nint x;\n// TODO: task"):
            first = scan()
        with patch("todo_issues.subprocess.check_output", return_value=b"src/a.c\0"), \
             patch("todo_issues.Path.read_text", return_value="\n\n// TODO: task\nint x;\n// TODO: task"):
            moved = scan()
        self.assertEqual(len(first), 2)
        self.assertEqual(first.keys(), moved.keys())
        self.assertNotEqual(list(first.values())[0]["line"], list(moved.values())[0]["line"])

    def test_create_repeat_close_reopen_and_manual_issue(self):
        manual = dict(number=1, title="manual", body="Manual task", state="open", labels=[{"name": "todo"}])
        api = FakeGitHub([manual])
        todos = {"a" * 64: {"path": "src/a.c", "line": 3, "text": "Save the tree"}}
        sync(api, todos, "https://example.test/blob/sha")
        self.assertEqual(len(api.data), 2)
        self.assertTrue(api.data[1]["body"].startswith("Save the tree\n"))
        api.calls.clear()
        sync(api, todos, "https://example.test/blob/sha")
        self.assertEqual(api.calls, [])
        sync(api, {}, "https://example.test/blob/sha")
        self.assertEqual(api.data[0]["state"], "open")
        self.assertEqual(api.data[1]["state"], "closed")
        sync(api, todos, "https://example.test/blob/sha")
        self.assertEqual(api.data[1]["state"], "open")
        self.assertEqual(len(api.data), 2)

    def test_discovery_failure_does_not_close_issues(self):
        api = FakeGitHub()
        with patch.object(api, "issues", side_effect=RuntimeError("API failed")):
            with self.assertRaises(RuntimeError):
                sync(api, {}, "unused")
        self.assertEqual(api.calls, [])


if __name__ == "__main__":
    unittest.main()
