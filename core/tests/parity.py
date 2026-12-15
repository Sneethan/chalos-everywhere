"""Compare C output to the original CLI, with all I/O intercepted offline."""
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "docs"))
from replay import Replay, DATA


def fixture(name):
    return json.loads((ROOT / "docs" / "live" / (name + ".json")).read_bytes())


def compare(binary):
    config = fixture("config")
    for index, loc in enumerate(config["locations"], 1):
        key = loc["id"]
        args = [str(index), "1", "3", "1", "1", "2", "2", "1", "2", "3,1",
                "3", "1", "2", "4", "3", "6"]
        calls, browser = Replay().run_cli(10, args, [
            config, fixture(key), DATA["checkout_response"]])
        browser.assert_called_once()
        expected = [body for method, _, body in calls if method == "POST"]
        output = subprocess.check_output([binary, key], cwd=ROOT)
        actual = [json.loads(line) for line in output.splitlines()]
        if actual != expected:
            raise AssertionError((key, actual, expected))
        print(f"{key}: menu and four-item checkout match upstream")


if __name__ == "__main__":
    compare(Path(sys.argv[1]).resolve())
