#!/usr/bin/env python3
"""Furrow ground station logger: records the kit's live telemetry into SQLite, one row per frame,
and exports runs as CSV for plotting or the dataset. Standard library only; runs on a laptop or a
Raspberry Pi joined to the mower's Wi-Fi.

  FURROW_TOKEN=... python3 ground/furrow_logger.py record --host 192.168.4.1 [--db furrow-runs.sqlite]
  python3 ground/furrow_logger.py runs
  python3 ground/furrow_logger.py export 3 > run3.csv
  python3 ground/furrow_logger.py selftest

The logger only subscribes to telemetry and never sends commands, but the kit still requires its
access token for the subscription (FURROW_TOKEN in the environment, or --token).
"""
import argparse, base64, csv, json, os, socket, sqlite3, struct, sys, threading, time

COLUMNS = ["t", "mode", "pause", "fault", "e", "n", "psi", "sigma", "v", "steer", "pedal", "xte", "progress",
           "fenceD", "blades", "gnss_fix", "gnss_sats", "gnss_sigma", "safety_state", "safety_causes",
           "safety_outputs", "supply_mv", "remote_age_ms", "rtcm_age_ms", "loop_us"]


def flatten(d):
    g, s = d.get("gnss", {}), d.get("safety", {})
    return [d.get("t"), d.get("mode"), d.get("pause"), d.get("fault"), d.get("e"), d.get("n"), d.get("psi"),
            d.get("sigma"), d.get("v"), d.get("steer"), d.get("pedal"), d.get("xte"), d.get("progress"),
            d.get("fenceD"), int(bool(d.get("blades"))), g.get("fix"), g.get("sats"), g.get("sigma"), s.get("state"),
            s.get("causes"), s.get("outputs"), s.get("supply_mv"), s.get("remote_age_ms"), d.get("rtcm_age_ms"),
            d.get("loop_us")]


# ------------------------------------------------------------------ minimal WebSocket client (RFC 6455)
class WebSocket:
    def __init__(self, host, port=80, path="/ws", timeout=5):
        self.s = socket.create_connection((host, port), timeout=timeout)
        key = base64.b64encode(os.urandom(16)).decode()
        req = (f"GET {path} HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n")
        self.s.sendall(req.encode())
        head = b""
        while b"\r\n\r\n" not in head:
            chunk = self.s.recv(1024)
            if not chunk:
                raise ConnectionError("closed during handshake")
            head += chunk
        status, self.buf = head.split(b"\r\n\r\n", 1)
        if b" 101 " not in status.split(b"\r\n", 1)[0]:
            raise ConnectionError(status.split(b"\r\n", 1)[0].decode(errors="replace"))

    def _read(self, n):
        while len(self.buf) < n:
            chunk = self.s.recv(4096)
            if not chunk:
                raise ConnectionError("closed")
            self.buf += chunk
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def send_text(self, text):
        p = text.encode()
        mask = os.urandom(4)
        hdr = bytes([0x81, 0x80 | len(p)]) if len(p) < 126 else bytes([0x81, 0x80 | 126]) + struct.pack(">H", len(p))
        self.s.sendall(hdr + mask + bytes(c ^ mask[i % 4] for i, c in enumerate(p)))

    def recv_text(self):
        while True:
            b0, b1 = self._read(2)
            op, n = b0 & 0x0F, b1 & 0x7F
            if n == 126:
                n = struct.unpack(">H", self._read(2))[0]
            elif n == 127:
                n = struct.unpack(">Q", self._read(8))[0]
            mask = self._read(4) if b1 & 0x80 else None
            data = self._read(n)
            if mask:
                data = bytes(c ^ mask[i % 4] for i, c in enumerate(data))
            if op == 0x1:
                return data.decode()
            if op == 0x8:
                raise ConnectionError("server closed")
            # ping/pong/binary ignored


# ------------------------------------------------------------------ storage
def open_db(path):
    db = sqlite3.connect(path)
    db.execute("CREATE TABLE IF NOT EXISTS runs (id INTEGER PRIMARY KEY, host TEXT, started REAL, ended REAL, frames INTEGER DEFAULT 0)")
    db.execute(f"CREATE TABLE IF NOT EXISTS telemetry (run INTEGER, wall REAL, {', '.join(c + ' REAL' for c in COLUMNS)}, raw TEXT)")
    db.execute("CREATE INDEX IF NOT EXISTS telemetry_run ON telemetry(run)")
    return db


def record(host, port, db_path, token, max_frames=None, out=sys.stderr):
    db = open_db(db_path)
    run = db.execute("INSERT INTO runs (host, started) VALUES (?, ?)", (host, time.time())).lastrowid
    db.commit()
    ws = WebSocket(host, port)
    ws.send_text(json.dumps({"token": token, "cmd": "subscribe"}))
    n = 0
    print(f"recording run {run} from {host}; Ctrl-C to stop", file=out)
    try:
        while max_frames is None or n < max_frames:
            txt = ws.recv_text()
            try:
                d = json.loads(txt)
            except ValueError:
                continue
            if "t" not in d:  # command replies
                if d.get("ok") is False:
                    print(f"kit refused: {d.get('error')}", file=out)
                    break
                continue
            db.execute(f"INSERT INTO telemetry VALUES (?, ?, {', '.join('?' * len(COLUMNS))}, ?)", [run, time.time(), *flatten(d), txt])
            n += 1
            if n % 50 == 0:
                db.commit()
    except KeyboardInterrupt:
        pass
    except ConnectionError as e:
        print(f"connection ended: {e}", file=out)
    finally:
        db.execute("UPDATE runs SET ended = ?, frames = ? WHERE id = ?", (time.time(), n, run))
        db.commit()
    print(f"run {run}: {n} frames", file=out)
    return run, n


def list_runs(db_path):
    for r in open_db(db_path).execute("SELECT id, host, datetime(started, 'unixepoch'), frames FROM runs ORDER BY id"):
        print(*r, sep="\t")


def export(db_path, run, f=sys.stdout):
    w = csv.writer(f)
    w.writerow(COLUMNS)
    for r in open_db(db_path).execute(f"SELECT {', '.join(COLUMNS)} FROM telemetry WHERE run = ? ORDER BY t", (run,)):
        w.writerow(r)


# ------------------------------------------------------------------ self test against a fake kit
def selftest():
    import hashlib, io, tempfile
    srv = socket.socket(); srv.bind(("127.0.0.1", 0)); srv.listen(1)
    port = srv.getsockname()[1]
    frames = [{"t": i * 0.1, "mode": 2, "e": 1.0 + i, "n": 2.0, "psi": 0.1, "sigma": 0.02, "v": 1.2, "xte": 0.03,
               "gnss": {"fix": 4, "sats": 21, "sigma": 0.01}, "safety": {"ok": True, "state": 2, "causes": 0},
               "rtcm_age_ms": 800, "blades": True} for i in range(120)]

    def serve():
        c, _ = srv.accept()
        req = b""
        while b"\r\n\r\n" not in req:
            req += c.recv(1024)
        key = [l.split(b": ")[1] for l in req.split(b"\r\n") if l.lower().startswith(b"sec-websocket-key")][0]
        acc = base64.b64encode(hashlib.sha1(key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest())
        c.sendall(b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + acc + b"\r\n\r\n")
        b0, b1 = c.recv(2)                         # the subscribe frame (masked, as from any client)
        n = b1 & 0x7F
        mask = c.recv(4); body = c.recv(n)
        sub_ = json.loads(bytes(x ^ mask[i % 4] for i, x in enumerate(body)))
        if sub_ != {"token": "t" * 32, "cmd": "subscribe"}:
            r = json.dumps({"ok": False, "error": "unauthorised"}).encode(); c.sendall(bytes([0x81, len(r)]) + r); c.close(); return
        r = json.dumps({"ok": True, "cmd": "subscribe"}).encode()
        c.sendall(bytes([0x81, len(r)]) + r)
        for fr in frames:
            p = json.dumps(fr).encode()
            hdr = bytes([0x81, len(p)]) if len(p) < 126 else bytes([0x81, 126]) + struct.pack(">H", len(p))
            c.sendall(hdr + p)
        c.sendall(bytes([0x88, 0]))
        c.close()

    threading.Thread(target=serve, daemon=True).start()
    with tempfile.TemporaryDirectory() as d:
        db = os.path.join(d, "t.sqlite")
        record("127.0.0.1", port, db, "t" * 32, out=io.StringIO())
        conn = open_db(db)
        n = conn.execute("SELECT COUNT(*) FROM telemetry").fetchone()[0]
        buf = io.StringIO(); export(db, 1, buf)
        rows = list(csv.reader(io.StringIO(buf.getvalue())))
        ok = n == len(frames) and len(rows) == len(frames) + 1 and float(rows[-1][COLUMNS.index("e")]) == frames[-1]["e"]
    print("selftest", "ok" if ok else "FAIL", f"({n} frames stored, {len(rows) - 1} exported)")
    return 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--db", default="furrow-runs.sqlite")
    sub = ap.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("record"); r.add_argument("--host", default="192.168.4.1"); r.add_argument("--port", type=int, default=80)
    r.add_argument("--token", default=os.environ.get("FURROW_TOKEN", ""))
    sub.add_parser("runs")
    e = sub.add_parser("export"); e.add_argument("run", type=int)
    sub.add_parser("selftest")
    a = ap.parse_args()
    if a.cmd == "record":
        if len(a.token) != 32:
            sys.exit("need the kit's 32-character access token: --token or FURROW_TOKEN")
        record(a.host, a.port, a.db, a.token)
    elif a.cmd == "runs":
        list_runs(a.db)
    elif a.cmd == "export":
        export(a.db, a.run)
    else:
        sys.exit(selftest())


if __name__ == "__main__":
    main()
