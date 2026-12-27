"""Fetches the components of the firmware into components/, or only those that are named:

    python3 fetch_repos.py [mooncake-ui ...]
"""

import json
import subprocess
import sys
from pathlib import Path


PROJECT_DIR = Path(__file__).resolve().parent


def git(path, *args, check=True, quiet=False):
    return subprocess.run(
        ["git", "-C", str(path), *args],
        check=check,
        text=True,
        stdout=subprocess.PIPE if quiet else None,
        stderr=subprocess.DEVNULL if quiet else None,
    )


def fetch_dependencies(names=()):
    repos = json.loads((PROJECT_DIR / "repos.json").read_text(encoding="utf-8"))
    if names:
        known = {Path(repo["path"]).name: repo for repo in repos}
        if unknown := [name for name in names if name not in known]:
            sys.exit(f"Not in repos.json: {', '.join(unknown)}. It has {', '.join(known)}.")
        repos = [known[name] for name in names]
    for repo in repos:
        path = PROJECT_DIR / repo["path"]
        if not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            git(PROJECT_DIR, "clone", "--no-checkout", repo["url"], str(path))

        ref = repo["branch"] + "^{commit}"
        target = git(path, "rev-parse", "--verify", ref, check=False, quiet=True)
        if target.returncode:
            git(path, "fetch", "--tags", "origin")
            target = git(path, "rev-parse", "--verify", ref, quiet=True)
        # A no-checkout clone may already have the correct HEAD but an empty worktree.
        git(path, "checkout", "--detach", target.stdout.strip())
        if repo.get("with_submodules"):
            git(path, "submodule", "update", "--init", "--recursive")

        if patch := repo.get("patch"):
            patch_file = str(PROJECT_DIR / patch)
            applied = git(path, "apply", "--reverse", "--check", patch_file, check=False, quiet=True)
            if applied.returncode:
                git(path, "apply", patch_file)


if __name__ == "__main__":
    fetch_dependencies(sys.argv[1:])
