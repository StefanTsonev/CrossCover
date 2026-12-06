"""Apply the CrossCover TLS changes to the pinned FreeInk SDK."""
from pathlib import Path
import subprocess


def apply_sdk_patch(project):
    project = Path(project).resolve()
    sdk = project / "freeink-sdk"
    patch = project / "scripts" / "freeink-secure-net.patch"
    command = ["git", "-C", str(sdk), "apply", "--whitespace=nowarn"]
    applied = subprocess.run(
        [*command, "--reverse", "--check", str(patch)], capture_output=True, check=False
    )
    if applied.returncode == 0:
        return
    subprocess.run([*command, "--check", str(patch)], check=True)
    subprocess.run([*command, str(patch)], check=True)


if "Import" in globals():
    Import("env")  # SCons injection
    apply_sdk_patch(env.subst("$PROJECT_DIR"))
elif __name__ == "__main__":
    apply_sdk_patch(Path(__file__).resolve().parents[1])
