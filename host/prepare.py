#!/usr/bin/env python3
"""Prepare a fresh lab without installing software or committing any changes."""
from email import policy
from email.parser import BytesParser
from hashlib import sha256
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
SOURCES = {
    "linux": ("https://git.kernel.org/pub/scm/linux/kernel/git/bluetooth/bluetooth-next.git",
              "0c7c851510a20a7151e0df64861ed380f17e07dc"),
    "bluez": ("https://github.com/bluez/bluez.git",
              "fc302ab6774cbf2ad20bd7a020bb0eff353863de"),
}


def patches(lab):
    (lab / "rfc").mkdir()
    for line in (HERE / "rfc.sha256").read_text().splitlines():
        digest, filename = line.split()
        number = Path(filename).stem
        mid = f"20261227102623.3485585-{number}-rolandschober1968@gmail.com"
        for archive in ("https://lore-kernel.gnuweeb.org", "https://lore.kernel.org"):
            try:
                content = subprocess.check_output([
                    "curl", "--max-time", "25", "-fsSL", "--retry", "2",
                    f"{archive}/linux-bluetooth/{mid}/raw",
                ])
                msg = BytesParser(policy=policy.default).parsebytes(content)
                body = (msg.get_body().get_content() + "\n").encode()
                if sha256(body).hexdigest() == digest:
                    (lab / filename).write_bytes(body)
                    break
            except (OSError, ValueError, AttributeError, subprocess.CalledProcessError) as exc:
                print(exc, file=sys.stderr)
        else:
            raise SystemExit(f"Could not verify {mid}")
        yield lab / filename


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: prepare.py NEW_DIRECTORY")
    lab = Path(sys.argv[1]).resolve()
    shutil.copytree(HERE / "guest", lab)
    series = list(patches(lab))
    for name, (url, revision) in SOURCES.items():
        repo = lab / name
        subprocess.run(["git", "init", "-q", repo], check=True)

        def git(*args):
            subprocess.run(["git", *args], cwd=repo, check=True)

        git("remote", "add", "origin", url)
        git("fetch", "--depth=1", "origin", revision)
        git("checkout", "--detach", revision)
        if name == "linux":
            for patch in series:
                git("apply", patch)
        for patch in sorted((HERE / "patches").glob(f"{name}-*.patch")):
            git("apply", patch)
        git("diff", "--check")
    print(f"Sources ready in {lab}")


if __name__ == "__main__":
    main()
