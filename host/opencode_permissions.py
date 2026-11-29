"""Read and answer permission requests from the local OpenCode 2 server."""

import base64
import http.client
import json
import re
from urllib.parse import quote, urlencode


class OpenCodeError(Exception):
    pass


class OpenCodePermissions:
    def __init__(self, password, directory, port=4096):
        credentials = base64.b64encode(f"opencode:{password}".encode()).decode("ascii")
        self.headers = {"Authorization": f"Basic {credentials}"}
        self.directory = directory
        self.location = urlencode({"location[directory]": directory})
        self.port = port

    def _request(self, method, path, body=None):
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=1)
        headers = self.headers
        if body is not None:
            body = json.dumps(body).encode("utf-8")
            headers = {**headers, "Content-Type": "application/json"}
        try:
            connection.request(method, f"{path}?{self.location}", body, headers)
            response = connection.getresponse()
            return response.status, response.read()
        except (OSError, http.client.HTTPException) as error:
            raise OpenCodeError(f"Cannot reach OpenCode on 127.0.0.1:{self.port}.") from error
        finally:
            connection.close()

    def pending(self):
        status, body = self._request("GET", "/api/permission/request")
        if status == 401:
            raise OpenCodeError("OpenCode rejected the password. Check OPENCODE_PASSWORD.")
        if status != 200:
            raise OpenCodeError(f"OpenCode permission list returned HTTP {status}.")
        try:
            requests = json.loads(body)["data"]
            if not isinstance(requests, list):
                raise TypeError
        except (ValueError, KeyError, TypeError) as error:
            raise OpenCodeError("OpenCode returned an invalid permission list.") from error
        return requests

    def reply(self, permission, approve):
        session_id = quote(permission["sessionID"], safe="")
        request_id = quote(permission["id"], safe="")
        decision = "once" if approve else "reject"
        path = f"/api/session/{session_id}/permission/{request_id}/reply"
        status, _ = self._request("POST", path, {"decision": decision})
        if status == 404:
            return False
        if status != 204:
            raise OpenCodeError(f"OpenCode permission reply returned HTTP {status}.")
        return True


def console_command(requests):
    if len(requests) != 1:
        return None
    permission = requests[0]
    if not isinstance(permission, dict) or permission.get("action") != "shell":
        return None
    if not all(isinstance(permission.get(key), str) and permission[key] for key in ("id", "sessionID")):
        return None
    resources = permission.get("resources")
    if not isinstance(resources, list) or len(resources) != 1:
        return None
    command = resources[0]
    # cut: show short plain commands, upgrade when the screen can show full tool details.
    if not isinstance(command, str) or len(command) > 48:
        return None
    return command if re.fullmatch(r"[\w./:\\-]+(?: [\w./:\\-]+)*", command, re.ASCII) else None
