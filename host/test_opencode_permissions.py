import itertools
import json
import unittest
from unittest.mock import Mock, patch

from host_serial import run_opencode
from opencode_permissions import OpenCodeError, OpenCodePermissions, console_command


def shell_request(request_id, command="git status --short"):
    return {"id": request_id, "sessionID": "ses_test", "action": "shell", "resources": [command]}


class ConsolePermissionTests(unittest.TestCase):
    def test_only_one_readable_shell_command_can_be_reviewed(self):
        short = shell_request("per_short")
        self.assertEqual(console_command([short]), "git status --short")
        self.assertIsNone(console_command([short, shell_request("per_next")]))
        self.assertIsNone(console_command([shell_request("per_long", "a" * 49)]))
        self.assertIsNone(console_command([shell_request("per_complex", "git status > out.txt")]))
        self.assertIsNone(console_command([{**short, "action": "edit"}]))

    def test_reply_matches_both_ids_and_does_not_save_permissions(self):
        client = OpenCodePermissions("test-password", "D:/example project")
        with patch.object(client, "_request", side_effect=[(204, b""), (404, b"")]) as request:
            permission = shell_request("per_test")
            self.assertTrue(client.reply(permission, True))
            self.assertFalse(client.reply(permission, False))
        path = "/api/session/ses_test/permission/per_test/reply"
        self.assertEqual(request.call_args_list, [
            unittest.mock.call("POST", path, {"decision": "once"}),
            unittest.mock.call("POST", path, {"decision": "reject"}),
        ])

    def test_serial_requests_cannot_reuse_an_old_decision(self):
        connection = Mock()
        first = shell_request("per_first")
        second = shell_request("per_second", "git log -1")
        third = shell_request("per_third")
        opencode = Mock()
        opencode.directory = "test-project"
        opencode.pending.side_effect = [[first], [first], [second], [second], [third], [],
                                        [{**third, "action": "edit"}], OpenCodeError("offline")]
        opencode.reply.return_value = True

        def snapshot():
            return [json.loads(line) for line in connection.write.call_args.args[0].splitlines()]

        def answer(session, approve):
            return {"t": "answer", "id": "opencode-0", "session": session, "approve": approve}

        def messages():
            yield {"t": "hello"}
            hello, task = snapshot()
            self.assertEqual((hello["mode"], task["s"], task["q"]),
                             ("opencode", "waiting", "git status --short"))
            old_session = hello["session"]
            yield answer(old_session, True)
            self.assertEqual(snapshot()[1]["s"], "approved")
            yield answer(old_session, True)
            hello, task = snapshot()
            self.assertNotEqual(hello["session"], old_session)
            self.assertEqual(task["q"], "git log -1")
            opencode.reply.assert_called_once_with(first, True)
            yield answer(hello["session"], False)
            self.assertEqual(snapshot()[1]["s"], "denied")
            yield None
            self.assertEqual(snapshot()[1]["s"], "waiting")
            yield answer(snapshot()[0]["session"], True)
            self.assertEqual(len(snapshot()), 1)
            yield None
            self.assertEqual(snapshot()[0]["status"], "desktop")
            yield None
            self.assertEqual(snapshot()[0]["status"], "offline")

        with patch("host_serial.serial_messages", return_value=messages()), \
                patch("host_serial.time.monotonic", side_effect=itertools.count()):
            run_opencode(connection, [opencode])

        self.assertEqual(opencode.reply.call_args_list, [
            unittest.mock.call(first, True), unittest.mock.call(second, False),
        ])

    def test_two_projects_with_the_same_command_receive_separate_decisions(self):
        connection = Mock()
        first = {**shell_request("per_first"), "sessionID": "ses_iiot"}
        second = {**shell_request("per_second"), "sessionID": "ses_cards"}
        iiot = OpenCodePermissions("test-password", "D:/Projects/iiot_project")
        cards = OpenCodePermissions("test-password", "D:/Projects/ai-cards")

        def snapshot():
            return [json.loads(line) for line in connection.write.call_args.args[0].splitlines()]

        def answer(hello, task, approve):
            return {"t": "answer", "id": task["id"], "session": hello["session"], "approve": approve}

        def messages():
            yield {"t": "hello"}
            hello, iiot_task = snapshot()
            yield None
            both, iiot_row, cards_row = snapshot()
            self.assertEqual(both["session"], hello["session"])
            self.assertEqual(iiot_row, iiot_task)
            self.assertEqual([row["title"] for row in (iiot_row, cards_row)], ["iiot_project", "ai-cards"])
            self.assertEqual(iiot_row["q"], cards_row["q"])
            self.assertNotEqual(iiot_row["id"], cards_row["id"])
            yield answer(both, iiot_row, True)
            self.assertEqual([row["s"] for row in snapshot()[1:]], ["approved", "waiting"])
            yield None
            remaining, cards_task = snapshot()
            self.assertEqual(cards_task, cards_row)
            self.assertNotEqual(remaining["session"], both["session"])
            yield answer(remaining, cards_task, False)
            self.assertEqual(snapshot()[1]["s"], "denied")
            yield None
            self.assertEqual(len(snapshot()), 1)

        def server_response(requests):
            return 200, json.dumps({"data": requests}).encode()

        with patch.object(iiot, "_request", side_effect=[
            server_response([first]), server_response([first]), server_response([first]),
            (204, b""), server_response([]), server_response([]), server_response([]),
        ]) as iiot_request, patch.object(cards, "_request", side_effect=[
            server_response([]), server_response([second]), server_response([second]),
            server_response([second]), server_response([second]), (204, b""), server_response([]),
        ]) as cards_request, patch("host_serial.serial_messages", return_value=messages()), \
                patch("host_serial.time.monotonic", side_effect=itertools.count()):
            run_opencode(connection, [iiot, cards])

        self.assertEqual([call for call in iiot_request.call_args_list if call.args[0] == "POST"], [
            unittest.mock.call("POST", "/api/session/ses_iiot/permission/per_first/reply", {"decision": "once"}),
        ])
        self.assertEqual([call for call in cards_request.call_args_list if call.args[0] == "POST"], [
            unittest.mock.call("POST", "/api/session/ses_cards/permission/per_second/reply", {"decision": "reject"}),
        ])


if __name__ == "__main__":
    unittest.main()
