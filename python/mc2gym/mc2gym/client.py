#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A small client for the game's bot interface (proto/mc2api.proto, M8 A3).

Start the game with -bot-port <port> (best with -fixedstep 33 for repeatable
runs), then:

    from mc2gym.client import Client   # scripts/mc2bot.py re-exports it
    c = Client(port)
    print(c.info())          # {'tick': ..., 'in_mission': ..., ...}
    c.step(30)               # run 30 game logic steps, then the game waits
    obs = c.observe()        # units, objectives, ... the player's team sees
    c.orders([order([obs["units"][0]["id"]], MOVE, x, y)])  # [''] = taken
    c.resume()               # the game runs on its own again
    c.quit()

or from the command line:

    python3 -m mc2gym.client <port> info | step <n> | observe [all] | resume | quit
    python3 -m mc2gym.client <port> move <x> <y> <unit id>... | attack <target id> <unit id>...
    python3 -m mc2gym.client <port> stop <unit id>...

(scripts/mc2bot.py takes the same arguments.)

No protobuf package is needed: the few messages are encoded here by hand,
like the game does (GameOS/gameos/bot/bot_proto.cpp).
"""

import socket
import struct
import sys

API_VERSION = 8

# Request oneof field numbers
PING, GET_INFO, STEP, RESUME, QUIT, GET_OBSERVATION, SEND_ORDERS = 2, 3, 4, 5, 6, 7, 8
# Response oneof field numbers
PONG, INFO, STEP_DONE, OK, OBSERVATION, ORDERS_DONE = 3, 4, 5, 6, 7, 8

# Unit.contact
CONTACT_NONE, CONTACT_SENSOR, CONTACT_VISUAL, CONTACT_OWN = 0, 1, 2, 3
# Order.kind
MOVE, ATTACK, ATTACK_POINT, STOP, JUMP, CAPTURE = 0, 1, 2, 3, 4, 5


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


def _int32(v):
    return v - (1 << 64) if v >= 1 << 63 else v


def _decode(data, schema):
    """A message as a dict. schema maps field number -> (name, type) with
    type one of "u" (unsigned), "i" (int32), "b" (bool), "f" (float), "s"
    (string), ("m", sub_schema) or ("r", sub_schema) (repeated message), "pf"
    (packed repeated float). Absent fields get proto3 defaults."""
    out = {}
    for name, kind in schema.values():
        out[name] = [] if kind in ("pf", "ru") or (isinstance(kind, tuple) and kind[0] == "r") else \
            "" if kind == "s" else 0.0 if kind == "f" else False if kind == "b" else 0
    for number, value in _fields(data):
        if number not in schema:
            continue
        name, kind = schema[number]
        if kind == "u":
            out[name] = value
        elif kind == "i":
            out[name] = _int32(value)
        elif kind == "b":
            out[name] = bool(value)
        elif kind == "f":
            out[name] = value
        elif kind == "s":
            out[name] = value.decode("utf-8", "replace")
        elif kind == "ru":
            out[name].append(value)
        elif kind == "pf":
            out[name] += list(struct.unpack("<%df" % (len(value) // 4), value)) if isinstance(value, bytes) else [value]
        elif kind[0] == "r":
            out[name].append(_decode(value, kind[1]))
        else:
            out[name] = _decode(value, kind[1])
    return out


WEAPON = {1: ("name", "s"), 2: ("ready", "b"), 3: ("ammo", "i"), 4: ("range", "f")}
UNIT = {1: ("id", "u"), 2: ("team", "i"), 3: ("commander", "i"), 4: ("name", "s"), 5: ("kind", "u"),
        6: ("x", "f"), 7: ("y", "f"), 8: ("z", "f"), 9: ("heading", "f"), 10: ("armor", "f"),
        11: ("armor_max", "f"), 12: ("internal", "f"), 13: ("internal_max", "f"), 14: ("destroyed", "b"),
        15: ("disabled", "b"), 16: ("contact", "u"), 17: ("weapons", ("r", WEAPON))}
OBJECTIVE = {1: ("title", "s"), 2: ("primary", "b"), 3: ("status", "u"), 4: ("has_marker", "b"),
             5: ("marker_x", "f"), 6: ("marker_y", "f"), 7: ("targets", "ru")}
BUILDING = {1: ("id", "u"), 2: ("team", "i"), 3: ("name", "s"), 4: ("kind", "u"), 5: ("x", "f"),
            6: ("y", "f"), 7: ("destroyed", "b"), 8: ("capturable", "b")}
# api 7: versus maps (M7)
CAPTURE_POINT = {1: ("x", "f"), 2: ("y", "f"), 3: ("base", "i"), 4: ("owner", "i"), 5: ("capturer", "i"),
                 6: ("progress_ms", "u")}
OBSERVATION = {1: ("tick", "u"), 2: ("scenario_time", "f"), 3: ("team", "i"), 4: ("map_x0", "f"),
               5: ("map_y0", "f"), 6: ("map_size", "f"), 7: ("grid", "u"), 8: ("heights", "pf"),
               9: ("units", ("r", UNIT)), 10: ("objectives", ("r", OBJECTIVE)),
               11: ("buildings", ("r", BUILDING)), 12: ("explored", "i"),
               13: ("points", ("r", CAPTURE_POINT)), 14: ("bars", "ru"), 15: ("versus_mode", "u"),
               16: ("bar_target", "u")}


def _len_field(number, body):
    return _varint((number << 3) | 2) + _varint(len(body)) + body


def _float_field(number, v):
    return _varint((number << 3) | 5) + struct.pack("<f", v)


def order(units, kind, x=0.0, y=0.0, target=0, walk=False):
    """One order for Client.orders(): units is a list of Unit.id."""
    return {"units": list(units), "kind": kind, "x": x, "y": y, "target": target, "walk": walk}


def _encode_order(o):
    body = b""
    if o["units"]:
        body += _len_field(1, b"".join(_varint(u) for u in o["units"]))
    if o["kind"]:
        body += b"\x10" + _varint(o["kind"])
    if o["x"]:
        body += _float_field(3, o["x"])
    if o["y"]:
        body += _float_field(4, o["y"])
    if o["target"]:
        body += b"\x28" + _varint(o["target"])
    if o["walk"]:
        body += b"\x30\x01"
    return body


class Error(Exception):
    pass


class Client:
    def __init__(self, port, host="127.0.0.1", timeout=60.0):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        # A port in the system's ephemeral range (Linux: 32768 up) that nobody
        # listens on yet can be given to this very socket: it then connects to
        # itself and keeps the game from listening there.
        if self.sock.getsockname() == self.sock.getpeername():
            # linger 0: gives the port back now, not after TIME_WAIT
            self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            self.sock.close()
            raise ConnectionRefusedError("nobody listens on port %d yet" % port)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.next_id = 1
        self.state_hash = 0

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
                 6: "in_mission", 7: "lockstep", 8: "step_ms", 9: "mission_result"}
        out = {"version": "", "api_version": 0, "tick": 0, "scenario_time": 0.0, "mission": "",
               "in_mission": False, "lockstep": False, "step_ms": 0, "mission_result": 0}
        _, sub = self._call(GET_INFO)
        for number, value in _fields(sub):
            if number in names:
                out[names[number]] = value
        out["version"] = out["version"].decode() if isinstance(out["version"], bytes) else out["version"]
        out["mission"] = out["mission"].decode() if isinstance(out["mission"], bytes) else out["mission"]
        out["in_mission"] = bool(out["in_mission"])
        out["lockstep"] = bool(out["lockstep"])
        out["mission_result"] = _int32(out["mission_result"])  # api 8: 1 won, -1 lost, outside missions
        return out

    def step(self, count=1):
        """Runs count game logic steps; returns (tick, scenario_time). The
        state hash after them is in self.state_hash (same game, same hash)."""
        _, sub = self._call(STEP, b"\x08" + _varint(count))
        tick, t = 0, 0.0
        self.state_hash = 0
        for number, value in _fields(sub):
            if number == 1:
                tick = value
            elif number == 2:
                t = value
            elif number == 3:
                self.state_hash = value
        return tick, t

    def observe(self, team=None, all_units=False, grid=0):
        """One team's view (default: the local player's team) as a dict:
        tick, scenario_time, team, map_x0/map_y0/map_size, grid, heights,
        units (id, team, name, x, y, armor, contact, weapons, ...),
        objectives (title, primary, status 0 open/1 done/2 failed)."""
        body = b""
        if team is not None:
            body += b"\x08" + _varint(team + 1)
        if all_units:
            body += b"\x10\x01"
        if grid:
            body += b"\x18" + _varint(grid)
        _, sub = self._call(GET_OBSERVATION, body)
        return _decode(sub, OBSERVATION)

    def orders(self, orders, team=None):
        """Gives orders (see order()) to units of the bot's team; returns one
        error string per order, empty when the units took it."""
        body = b""
        if team is not None:
            body += b"\x08" + _varint(team + 1)
        for o in orders:
            body += _len_field(2, _encode_order(o))
        _, sub = self._call(SEND_ORDERS, body)
        return [v.decode("utf-8", "replace") for n, v in _fields(sub) if n == 1]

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
    elif cmd == "observe":
        obs = c.observe(all_units="all" in sys.argv[3:])
        print("tick %d, %.1f s, team %d: %d units, %d objectives" % (
            obs["tick"], obs["scenario_time"], obs["team"], len(obs["units"]), len(obs["objectives"])))
        for u in obs["units"]:
            print("  %(id)5d team %(team)d %(name)-14s (%(x).0f, %(y).0f) armor %(armor).0f/%(armor_max).0f "
                  "contact %(contact)d weapons %(nweap)d" % dict(u, nweap=len(u["weapons"])))
        for b in obs["buildings"]:
            print("  %(id)10d team %(team)d %(name)-14s (%(x).0f, %(y).0f) %(state)s" % dict(
                b, state="destroyed" if b["destroyed"] else ("capturable" if b["capturable"] else "")))
        for o in obs["objectives"]:
            print("  objective %s %s: %s" % ("primary" if o["primary"] else "secondary", o["status"], o["title"]))
    elif cmd in ("move", "attack", "stop"):
        a = sys.argv[3:]
        if cmd == "move":
            o = order([int(u) for u in a[2:]], MOVE, float(a[0]), float(a[1]))
        elif cmd == "attack":
            o = order([int(u) for u in a[1:]], ATTACK, target=int(a[0]))
        else:
            o = order([int(u) for u in a], STOP)
        print(c.orders([o]))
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
