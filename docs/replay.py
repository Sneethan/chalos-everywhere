"""Exercise the upstream CLI with synthetic responses and no network or browser."""
import io
import json
import sys
import unittest
from contextlib import redirect_stdout
from datetime import datetime
from email.message import Message
from pathlib import Path
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "chalos"))
from chalos import chalos as cli

DATA = json.loads((HERE / "example.json").read_text())
CONFIG = "https://chalos.s3.us-east-2.amazonaws.com/config.json"


class Replay(unittest.TestCase):
    def run_cli(self, hour, answers, responses):
        calls = []

        def respond(req, timeout):
            calls.append((req.get_method(), req.full_url,
                          json.loads(req.data) if req.data else None,
                          dict(req.header_items()), timeout))
            body = responses[len(calls) - 1]
            stream = io.BytesIO(json.dumps(body).encode("utf-8"))
            stream.headers = Message()
            return stream

        now = datetime(2024, 1, 1, hour, tzinfo=cli.PST)
        output = io.StringIO()
        with patch.object(cli.urllib.request, "urlopen", respond), \
             patch.object(cli.webbrowser, "open") as browser, \
             patch.object(cli, "now_epoch_millis", return_value=int(now.timestamp()*1000)), \
             patch("builtins.input", side_effect=answers), redirect_stdout(output):
            result = cli.main(["--fast"])
        self.assertEqual(result, 0, output.getvalue())
        self.assertEqual(len(calls), len(responses))
        for method, _, _, headers, timeout in calls:
            self.assertEqual(timeout, 10)
            self.assertEqual(headers["User-agent"], "chalos-cli/0.1")
            if method == "POST":
                self.assertEqual(headers["Content-type"], "application/json")
                self.assertEqual(headers["Accept"], "application/json")
        return [call[:3] for call in calls], browser

    def test_cart(self):
        answers = ["1",                      # location
                   "1", "3", "1", "2", "1",  # empanadas
                   "2", "1", "1", "2,1,2",  # burrito, duplicate modifier
                   "3", "2", "2",           # sandwich
                   "4", "2", "6"]           # coffee, checkout
        calls, browser = self.run_cli(10, answers, [
            DATA["config"], DATA["menu_response"], DATA["checkout_response"]])
        self.assertEqual(calls, [
            ("GET", CONFIG, None),
            ("POST", DATA["config"]["lambda_menu_url"], DATA["menu_request"]),
            ("POST", DATA["config"]["lambda_checkout_url"], DATA["checkout_request"])])
        browser.assert_called_once_with(DATA["checkout_response"]["checkout_url"],
                                        new=2, autoraise=True)

    def test_closed(self):
        calls, browser = self.run_cli(17, ["1"], [DATA["config"]])
        self.assertEqual(calls, [("GET", CONFIG, None)])
        browser.assert_not_called()

    def test_missing_link_then_exit(self):
        calls, browser = self.run_cli(10, ["1", "4", "2", "6", "7"],
                                      [DATA["config"], DATA["menu_response"], {}])
        self.assertEqual([c[0] for c in calls], ["GET", "POST", "POST"])
        browser.assert_not_called()


if __name__ == "__main__":
    unittest.main()
