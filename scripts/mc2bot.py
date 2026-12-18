#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A small client for the game's bot interface (proto/mc2api.proto, M8 A3).

Start the game with -bot-port <port> (best with -fixedstep 33 for repeatable
runs), then:

    from mc2bot import Client
    c = Client(port)
    print(c.info())          # {'tick': ..., 'in_mission': ..., ...}
    c.step(30)               # run 30 game logic steps, then the game waits
    c.resume()               # the game runs on its own again
    c.quit()

or from the command line:

    mc2bot.py <port> info | step <n> | resume | quit

No protobuf package is needed: the few messages are encoded here by hand,
like the game does (GameOS/gameos/bot/bot_proto.cpp).
"""

import socket
import struct
import sys

API_VERSION = 1

# Request oneof field numbers
PING, GET_INFO, STEP, RESUME, QUIT = 2, 3, 4, 5, 6
# Response oneof field numbers
PONG, INFO, STEP_DONE, OK = 3, 4, 5, 6


def _varint(v):
    out = bytearray()
    while v >= 0x80:
        out.append((v & 0x7F) | 0x80)
        v >>= 7
    out.append(v)
    return bytes(out)


def _fields(data):
    """(number, value) pairs; value is an int, or bytes for length-delimited
    fields, or a float for fixed32 fields."""
    i = 0
    while i < len(data):
        tag, i = _read_varint(data, i)
        number, wire = tag >> 3, tag & 7
        if wire == 0:
            value, i = _read_varint(data, i)
        elif wire == 2:
            n, i = _read_varint(data, i)
            value, i = data[i:i + n], i + n
        elif wire == 5:
            value, i = struct.unpack("<f", data[i:i + 4])[0], i + 4
        elif wire == 1:
            value, i = struct.unpack("<Q", data[i:i + 8])[0], i + 8
        else:
            raise ValueError("unsupported wire type %d" % wire)
        yield number, value


def _read_varint(data, i):
    v, shift = 0, 0
    while True:
        b = data[i]
        i += 1
        v |= (b & 0x7F) << shift
        if not b & 0x80:
            return v, i
        shift += 7


class Error(Exception):
    pass


class Client:
    def __init__(self, port, host="127.0.0.1", timeout=60.0):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.next_id = 1

    def close(self):
        self.sock.close()

    def _call(self, kind, body=b""):
        rid = self.next_id
        self.next_id += 1
        msg = b"\x08" + _varint(rid) + _varint((kind << 3) | 2) + _varint(len(body)) + body
        self.sock.sendall(struct.pack("<I", len(msg)) + msg)
        n = struct.unpack("<I", self._recv(4))[0]
        reply = self._recv(n)
        rkind, sub, error, got_id = None, b"", "", 0
        for number, value in _fields(reply):
            if number == 1:
                got_id = value
            elif number == 2:
                error = value.decode("utf-8", "replace")
            else:
                rkind, sub = number, value
        if got_id != rid:
            raise Error("answer to request %d, expected %d" % (got_id, rid))
        if error:
            raise Error(error)
        return rkind, sub

    def _recv(self, n):
        data = b""
        while len(data) < n:
            chunk = self.sock.recv(n - len(data))
            if not chunk:
                raise Error("the game closed the connection")
            data += chunk
        return data

    def ping(self):
        return self._call(PING)[0] == PONG

    def info(self):
        names = {1: "version", 2: "api_version", 3: "tick", 4: "scenario_time", 5: "mission",
                 6: "in_mission", 7: "lockstep", 8: "step_ms"}
        out = {"version": "", "api_version": 0, "tick": 0, "scenario_time": 0.0, "mission": "",
               "in_mission": False, "lockstep": False, "step_ms": 0}
        _, sub = self._call(GET_INFO)
        for number, value in _fields(sub):
            if number in names:
                out[names[number]] = value
        out["version"] = out["version"].decode() if isinstance(out["version"], bytes) else out["version"]
        out["mission"] = out["mission"].decode() if isinstance(out["mission"], bytes) else out["mission"]
        out["in_mission"] = bool(out["in_mission"])
        out["lockstep"] = bool(out["lockstep"])
        return out

    def step(self, count=1):
        """Runs count game logic steps; returns (tick, scenario_time)."""
        _, sub = self._call(STEP, b"\x08" + _varint(count))
        tick, t = 0, 0.0
        for number, value in _fields(sub):
            if number == 1:
                tick = value
            elif number == 2:
                t = value
        return tick, t

    def resume(self):
        self._call(RESUME)

    def quit(self):
        self._call(QUIT)


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    c = Client(int(sys.argv[1]))
    cmd = sys.argv[2]
    if cmd == "info":
        print(c.info())
    elif cmd == "step":
        print(c.step(int(sys.argv[3]) if len(sys.argv) > 3 else 1))
    elif cmd == "resume":
        c.resume()
    elif cmd == "quit":
        c.quit()
    else:
        print("unknown command " + cmd)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
