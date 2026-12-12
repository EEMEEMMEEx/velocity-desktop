#!/usr/bin/env python3
"""A stand-in for greetd, for testing velocity-greeter without logging anyone in.

    tools/headless/fake-greetd.py SOCKET [LOG]
    GREETD_SOCK=SOCKET velocity-greeter ...

Speaks greetd's IPC (greetd-ipc(7): a native-endian 32-bit length, then JSON). Every account's
password is "sphere"; the account "otp" is also asked a visible "Verification code" (any answer
passes), and "locked" gets an info message and then an error. Each request is printed (passwords
as ***) and appended to LOG, start_session with its command and environment.
"""
import json
import os
import socket
import struct
import sys

path = sys.argv[1]
log = open(sys.argv[2], "a") if len(sys.argv) > 2 else None
try:
    os.unlink(path)
except FileNotFoundError:
    pass
srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
srv.bind(path)
srv.listen(1)


def note(line):
    print(line, flush=True)
    if log:
        log.write(line + "\n")
        log.flush()


def recv_exact(c, n):
    b = b""
    while len(b) < n:
        d = c.recv(n - len(b))
        if not d:
            return None
        b += d
    return b


def send(c, obj):
    data = json.dumps(obj).encode()
    c.sendall(struct.pack("=I", len(data)) + data)


while True:
    conn, _ = srv.accept()
    user, step = None, 0
    while True:
        head = recv_exact(conn, 4)
        if head is None:
            break
        req = json.loads(recv_exact(conn, struct.unpack("=I", head)[0]))
        shown = dict(req)
        if "response" in shown and step <= 1:
            shown["response"] = "***" if shown["response"] == "sphere" else "*** (wrong)"
        note("request " + json.dumps(shown, ensure_ascii=False))
        t = req.get("type")
        if t == "create_session":
            user, step = req["username"], 0
            if user == "locked":
                step = 10
                send(conn, {"type": "auth_message", "auth_message_type": "info", "auth_message": "This account is locked."})
            else:
                send(conn, {"type": "auth_message", "auth_message_type": "secret", "auth_message": "Password: "})
        elif t == "post_auth_message_response":
            if step == 10:
                send(conn, {"type": "error", "error_type": "error", "description": "Account locked by the administrator"})
                user = None
            elif step == 0:
                if req.get("response") != "sphere":
                    send(conn, {"type": "error", "error_type": "auth_error", "description": "pam_authenticate: AUTH_ERR"})
                    user = None
                elif user == "otp":
                    step = 1
                    send(conn, {"type": "auth_message", "auth_message_type": "visible", "auth_message": "Verification code: "})
                else:
                    send(conn, {"type": "success"})
            else:
                send(conn, {"type": "success"})
        elif t == "start_session":
            note("START " + json.dumps({"user": user, "cmd": req.get("cmd"), "env": req.get("env")}))
            send(conn, {"type": "success"})
        elif t == "cancel_session":
            user = None
            send(conn, {"type": "success"})
        else:
            send(conn, {"type": "error", "error_type": "error", "description": "unknown request"})
    conn.close()
