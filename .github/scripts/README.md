# TODO issue synchronization

`todo-issues.yml` runs after pushes to the repository's default branch and
can also be run manually on that branch. It uses the built-in `GITHUB_TOKEN`
with `contents: read` and `issues: write`; no personal access token is needed.
GitHub Issues must be enabled for the repository.

The scanner reads tracked C/C++ and assembly files under `src/`. It recognizes
`TODO:` inside `//`, `/* ... */`, and assembly `;` comments, ignoring string
literals. Descriptions include the text after `TODO:` through the rest of the
comment (or the next `TODO:`). Consecutive `//` lines form one comment.
Each occurrence gets a separate issue labeled `todo`, with a source link.
The label is created automatically if missing.

Issues are matched by file path, whitespace-normalized description, and
occurrence number for identical comments in the same file. Moving a comment
within its file does not create another issue. Changing its description or
moving it to another file closes the previous issue and creates a new one.
Identical comments in the same file are interchangeable when one is removed.

Only issues with the workflow's hidden tracking marker are managed. Other
issues, including manually created `todo` issues, are left alone. Removing a
TODO closes its issue; restoring it reopens the same issue. Manually closing
an issue while its TODO remains will cause it to reopen on the next sync.
The workflow owns managed issue titles and descriptions; use issue comments
for discussion rather than editing their descriptions.

Runs are serialized and scan the latest default-branch checkout to avoid
older queued runs restoring stale issue state. A failed API request fails
the run; the next run reconciles any changes already made.

Local checks (no GitHub API calls):

```sh
python3 .github/scripts/todo_issues.py --dry-run
python3 -m unittest discover -s .github/scripts -p 'test_*.py'
```

See GitHub's [GITHUB_TOKEN documentation](https://docs.github.com/en/actions/tutorials/authenticate-with-github_token)
for workflow permission configuration.
