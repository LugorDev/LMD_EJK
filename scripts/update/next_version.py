"""Choose an LMD_EJK version from published release names, ignoring inherited tags."""
import re
import sys


def next_version(channel, releases):
    stable = [int(m[1]) for tag in releases if (m := re.fullmatch(r"1\.0\.(\d+)", tag))]
    patch = max(stable, default=-1)
    if channel == "stable":
        return f"1.0.{patch + 1}"
    if channel != "beta" or patch < 0:
        raise ValueError("A beta requires a published stable release")
    base = f"1.0.{patch}-beta."
    builds = [int(m[1]) for tag in releases if (m := re.fullmatch(re.escape(base) + r"(\d+)", tag))]
    return base + str(max(builds, default=0) + 1)


if __name__ == "__main__":
    print(next_version(sys.argv[1], sys.stdin.read().splitlines()))
