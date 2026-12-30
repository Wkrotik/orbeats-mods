"""Song Downloader's finished file against a small BeatSaver on this computer. The songs have to become the same files as in OrBeats Manager."""
import contextlib, hashlib, http.server, io, json, os, ssl, subprocess, threading, time, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
API, FILES = "api.beatsaver.com", "r2cdn.beatsaver.com"


def pack(folder, change=None):
    files = {p.name: p.read_bytes() for p in sorted(folder.iterdir()) if p.is_file()}
    if change:
        change(files)
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            z.writestr(name, data)
    return out.getvalue()


def hash_of(data):
    """As BeatSaver does it: the info, then each chart."""
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        names = {name.lower(): name for name in z.namelist()}
        info = z.read(names["info.dat"])
        about = json.loads(info.decode("utf-8-sig"))
        charts = [d["_beatmapFilename"] for s in about["_difficultyBeatmapSets"] for d in s["_difficultyBeatmaps"]] if "_difficultyBeatmapSets" in about else \
            [f for d in about["difficultyBeatmaps"] for f in (d["beatmapDataFilename"], d["lightshowDataFilename"])]
        return hashlib.sha1(info + b"".join(z.read(names[c.lower()]) for c in charts)).hexdigest()


def card(key, hash, title="A map", old=False):
    version = lambda h: {"hash": h, "downloadURL": f"https://{FILES}/{h}.zip", "coverURL": f"https://{FILES}/{h}.jpg", "previewURL": f"https://{FILES}/{h}.mp3", "diffs": []}
    return {"id": key, "name": title, "metadata": {"songName": title, "songSubName": "", "songAuthorName": "Somebody", "levelAuthorName": "Mapper", "bpm": 120, "duration": 60},
            "stats": {"score": .9}, "versions": [version("f" * 40 if old else hash)]}


def certificates(folder):
    run = lambda *a: subprocess.run(["openssl", *a], cwd=folder, check=True, capture_output=True)
    for name in ("ca", "other"):
        run("req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", f"{name}.key", "-out", f"{name}.pem", "-days", "2", "-subj", f"/CN=Test {name}")
    (folder / "names").write_text(f"subjectAltName=DNS:{API},DNS:{FILES}\n")
    run("req", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", "server.key", "-out", "server.csr", "-subj", "/CN=server")
    run("x509", "-req", "-in", "server.csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial", "-out", "server.pem", "-days", "2", "-extfile", "names")


@contextlib.contextmanager
def server(folder, replies, asked):
    class Handler(http.server.BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def do_GET(self):
            asked.append(self.path)
            status, body, cut = replies.get((self.headers["Host"], self.path), (404, b"{}", 0))
            self.send_response(status)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body[:len(body) - cut])
            if cut:
                self.close_connection = True

        def log_message(self, *_):
            pass
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(folder / "server.pem", folder / "server.key")
    web = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    web.handle_error = lambda *_: None  # A client that does not trust it hangs up.
    web.socket = context.wrap_socket(web.socket, server_side=True)
    threading.Thread(target=web.serve_forever, daemon=True).start()
    try:
        yield web.server_address[1]
    finally:
        web.shutdown()


def files_in(root):
    return {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted((root / "data/orbeats/songs").rglob("*")) if p.is_file()}


def check(elf, orbeats, work, more=()):
    """more: further maps, as .zip files."""
    work.mkdir()
    certificates(work)
    runner, tool = work / "run", orbeats / "app/build/host/orbtool"
    if (orbeats / "app/build/fast/orbtool").exists() and more:
        tool = orbeats / "app/build/fast/orbtool"
    subprocess.run(["clang++", "-std=c++17", "-O1", "-g", "-Wall", "-Wno-c99-designator", "-I", orbeats / "app", ROOT / "tests/song-downloader.cpp", "-o", runner, "-lpthread", "-ldl"], check=True)
    sample = orbeats / "app/tests/sample-map"

    def mark(key, value):
        def change(files):
            info = json.loads(files["Info.dat"])
            key(info, value)
            files["Info.dat"] = json.dumps(info).encode()
        return change
    named = lambda name: pack(sample, mark(lambda i, v: i.__setitem__("_songName", v), name))
    NEEDS = lambda i, v: [d.setdefault("_customData", {}).__setitem__("_requirements", v) for s in i["_difficultyBeatmapSets"] for d in s["_difficultyBeatmaps"]], ["Noodle Extensions"]
    needs = pack(sample, mark(*NEEDS))
    good = [(f"a{i}", data, 7 if i > 1 else 0) for i, data in enumerate([named("One"), named("Zwei – 二"), *(Path(p).read_bytes() for p in more)])] + [("b0", needs, 1), ("b1", pack(sample, lambda f: (mark(*NEEDS)(f), f.__setitem__("Info.dat", f["Info.dat"] + b"\n"))), 0)]
    replies, reference, root = {}, work / "manager", work / "game"
    for folder in (reference, root):
        (folder / "data/orbeats/songs").mkdir(parents=True)
    (reference / "data/http").mkdir()
    put = lambda host, path, status, body, cut=0: replies.__setitem__((host, path), (status, body, cut))
    fine = []
    for key, data, mods in good:
        hash = hash_of(data)
        reply = json.dumps(card(key, hash, f"Map {key}")).encode()
        put(API, f"/maps/hash/{hash}", 200, reply), put(FILES, f"/{hash}.zip", 200, data)
        for url, body in ((f"https://{API}/maps/id/{key}", reply), (f"https://{FILES}/{hash}.zip", data)):
            (reference / "data/http" / hashlib.sha256(f"{url}\n".encode()).hexdigest()).write_bytes(body)
        done = subprocess.run([tool, "install", key], capture_output=True, text=True, env={**os.environ, "ORBEATS_ROOT": str(reference), "ORBEATS_HTTP_FIXTURES": "1", "ORBEATS_MODS": str(mods)})
        fine.append((hash, mods, done.stdout.split(" ")[0] if done.returncode == 0 else None, done.stderr.strip().replace("in Mods", "in OrBeats Manager")))

    def bad(name, status=200, reply=None, file=None, cut=0, old=False):
        data = named(name)
        hash = hash_of(data)
        put(API, f"/maps/hash/{hash}", status, json.dumps(card(name, hash, old=old)).encode() if reply is None else reply)
        put(FILES, f"/{hash}.zip", 200, data if file is None else file, cut)
        return hash
    trouble = {bad("c1", status=404): ("does not have this file", 0), bad("c2", status=503): ("answered with error 503", 1), bad("c3", reply=b"<html>"): ("BeatSaver sent an unreadable answer.", 1), bad("c4", file=named("other")): ("The download does not match BeatSaver's checksum.", 0),
               bad("c5", file=b"PK nothing"): ("The map download is not a valid zip file.", 0), bad("c6", cut=5000): ("ended too early.", 1), bad("c7", reply=json.dumps({**card("c7", "0" * 40), "versions": []}).encode()): ("This map has no published version.", 0)}
    replaced = bad("c8", old=True)  # BeatSaver lists only the newest version, but still has the files of this one.
    asked = []

    def play(maps, ca="ca.pem", root=root):
        start = time.time()
        done = subprocess.run([runner, elf, root, *maps], capture_output=True, text=True, timeout=100, env={**os.environ, "ORB_TEST_PORT": str(port), "ORB_TEST_CA": str(work / ca)})
        lines = [line.split("\t") for line in done.stdout.splitlines()]
        assert lines and "no stand-in" not in done.stderr and "0 problems" in lines[-1][0], (done.returncode, done.stderr[-3000:], done.stdout)
        return {line[0]: line[1:] for line in lines[:-1]}, lines[-1][0], done.stderr, time.time() - start
    with server(work, replies, asked) as port:
        got, end, first, seconds = play([f"{hash}:{mods}" for hash, mods, _, _ in fine])
        for hash, _, level, why in fine:
            assert got[hash][0] == ("saved" if level else "failed") and (got[hash][2] == level if level else len(got[hash][2]) > 9 and got[hash][2][1:-1] in why), (got[hash], level, why)
        mine, theirs = files_in(root), files_in(reference)
        assert mine and mine == theirs, {name for name in {*mine, *theirs} if mine.get(name) != theirs.get(name)}
        assert "saved 1, then 0" in end and int(end.split(". ")[1].split(" MB")[0]) <= 24, end
        assert len(asked) == 2 * len(fine), asked
        got, _, log, _ = play([*trouble, replaced])
        for hash, (why, again) in trouble.items():
            assert got[hash][0] == "failed" and why in got[hash][2] and got[hash][2] and got[hash][3] == str(again), (why, got[hash])
        assert got[replaced][0] == "saved" and len(files_in(root)) > len(mine), got[replaced]
        assert not list((root / "data/orbeats/songs").rglob("*.new")) and not list((root / "data/orbeats/songs").rglob("*.tmp"))
        before = files_in(root)
        got, _, log, _ = play([hash for hash, _, level, _ in fine[:1]], ca="other.pem")
        assert [line[0] for line in got.values()] == ["failed"] and "secure connection" in str(got) and "flags 0x8" in log and files_in(root) == before, (got, log)
    most = max(int(line.split("up to ")[1].split(" MB")[0]) for line in first.splitlines() if "memory: up to" in line)
    return f"{sum(bool(level) for _, _, level, _ in fine)} of {len(fine)} maps became the same files as in the Manager in {seconds:.1f} s with up to {most} MB of memory, and {len(trouble) + 1} kinds of trouble are survived"


if __name__ == "__main__":
    import sys
    print(check(Path(sys.argv[1]).resolve(), ROOT.parent / "Orbeats", Path(sys.argv[2]).resolve(), sys.argv[3:]))
