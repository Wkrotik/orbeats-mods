"""Song Downloader's finished file against a small BeatSaver on this computer. The songs have to become the same files as in OrBeats Manager."""
import contextlib, hashlib, http.server, io, json, os, ssl, struct, subprocess, threading, time, zipfile, zlib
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


def picture(top, bottom):
    """A PNG of 200 x 200 with two colours, each 3 bytes."""
    part = lambda name, data: struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    rows = b"".join(b"\0" + (top if y < 100 else bottom) * 200 for y in range(200))
    return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", 200, 200, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows)) + part(b"IEND", b"")


def search(runner, elf, root, port, ca, replies, asked, hold, song, other):
    """The page beside the main menu, as in mods/song-downloader/page.h. song, other: the hash and the file of maps that can be installed. hold: how many seconds the answer takes."""
    q = lambda page, words="", sort="Rating", more="": f"/search/text/{page}?q={words}&sortOrder={sort}{more}"
    put = lambda path, body, status=200, host=API: replies.__setitem__((host, path), (status, body if isinstance(body, bytes) else json.dumps(body).encode(), 0))
    hashes = [song[0]] + [hashlib.sha1(b"map %d" % i).hexdigest() for i in range(1, 26)]
    maps = [card(f"{i:x}0", h, f"Song {i}") for i, h in enumerate(hashes)]
    maps[1] |= {"ranked": True}
    maps[1]["metadata"] |= {"songName": "a <b>\n" + "ü" * 80, "songAuthorName": "<i>", "levelAuthorName": ""}
    maps[1]["versions"][0]["diffs"] = [{"characteristic": "Standard", "difficulty": "Hard", "ne": True, "chroma": True}, {"characteristic": "Standard", "difficulty": "Easy", "me": True, "cinema": True, "vivify": True}]
    maps[2]["metadata"] |= {"songName": "", "songAuthorName": ""}
    maps[2]["name"] = ""
    for i, h in enumerate(hashes):
        put(f"/{h}.jpg", picture(bytes([i, 0, 9]), bytes([200, 100, i])) if i != 3 else b"no picture", host=FILES)
    del replies[FILES, f"/{hashes[4]}.jpg"]
    put(q(0), {"docs": maps[:20]}), put(q(1), {"docs": [maps[19], {"id": "odd"}, *maps[20:]]}), put(q(2), {"docs": []})  # Something new has moved one to the next page.
    put(q(0, "50", "Relevance"), {"docs": maps[7:9]}), put("/maps/id/50", maps[5]), put(q(0, "50", "Latest", "&ranked=true"), {"docs": maps[1:2]})
    put(q(0, "%C3%A9%20%26%20x", "Curated"), {"docs": []}), put(q(0, "broken", "Relevance"), b"<html>"), put(q(0, "busy", "Relevance"), b"{}", 503)

    def page(*steps, ca=ca):
        asked.clear()
        done = subprocess.run([runner, elf, root, "find", *steps], capture_output=True, text=True, timeout=60, env={**os.environ, "ORB_TEST_PORT": str(port), "ORB_TEST_CA": str(ca)})
        lines = [line.split("\t") for line in done.stdout.splitlines()]
        assert lines and done.returncode == 0 and "no stand-in" not in done.stderr and lines[-1][0].endswith("0 problems"), (done.returncode, done.stderr[-3000:], done.stdout)
        out = []
        for line in lines[:-1]:
            out.append((line[1:], [])) if line[0] == "state" else out[-1][1].append(line[1:])
        return out, int(lines[-1][0].split(" MB")[0]), list(asked)
    color = lambda i: f"ff{i:02x}64c8 ff0900{i:02x}"  # The lowest row first, and red in the lowest byte.
    # The first page. Only the covers of this page and the next one are loaded, and first those that are seen.
    (((count, busy, more, why), cards),), _, asks = page("start,,3,0,5", "wait", "cards")
    assert (count, busy, more, why) == ("20", "0", "1", "") and [c[0] for c in cards] == hashes[:20], (count, busy, more, why, cards)
    assert asks == [q(0)] + [f"/{h}.jpg" for h in hashes[:10]], asks
    assert [c[5] for c in cards] == ["" if i in (3, 4) or i > 9 else color(i) for i in range(20)], cards
    assert cards[1][1:4] == ["a <\u200bb> " + "ü" * 54, "<\u200bi> [<color=#ADADAD>ME</color>, NE, Chroma, <color=#ADADAD>Cinema</color>, <color=#ADADAD>Vivify</color>]", "1"], cards[1]
    assert cards[0][1:5] == ["Song 0", "Somebody [<color=#67C16F>Mapper</color>]", "0", ""] and cards[2][1:3] == ["Without a name", "[<color=#67C16F>Mapper</color>]"], (cards[0], cards[2])
    # Further pages, until there are none. A cover that was given back comes again.
    (_, ((count, _, more, _), cards)), _, asks = page("start,,0,0,0", "wait", "cards", "more", "wait", "first,15", "wait", "more", "wait", "forget,15", "first,14", "wait", "more", "cards")
    assert (count, more) == ("26", "0") and [c[0] for c in cards] == hashes and [a for a in asks if "search" in a] == [q(0), q(1), q(2)], (count, more, asks)
    assert [i for i in range(26) if cards[i][5]] == [i for i in range(25) if i not in (3, 4)] and asks.count(f"/{hashes[15]}.jpg") == 2 and asks.count(f"/{hashes[4]}.jpg") == 1, (cards, asks)
    # Words, a map's ID first, other orders and filters, nothing found, and only the last one of several searches.
    out, _, asks = page("start,50,3,0,0", "wait", "cards", "start,50,1,1,0", "wait", "cards", "start,\u00e9 & x,2,0,0", "wait", "cards", "start,,0,0,0", "start,50,1,1,0", "wait", "cards")
    assert [[c[0] for c in cards] for _, cards in out] == [[hashes[5], *hashes[7:9]], [hashes[1]], [], [hashes[1]]] and out[2][0] == ["0", "0", "0", ""], out
    # Trouble, and once more afterwards.
    out, _, asks = page("start,busy,3,0,0", "wait", "cards", "more", "wait", "cards", "start,broken,3,0,0", "wait", "cards", "start,,0,0,0", "wait", "cards")
    assert [state[0] for state, _ in out] == ["0", "0", "0", "20"] and "answered with error 503" in out[0][0][3] and out[0][0] == out[1][0] and out[0][0][2] == "1" and "unreadable" in out[2][0][3] and not out[3][0][3], out
    assert asks.count(q(0, "busy", "Relevance")) == 2, asks
    out, _, _ = page("start,,0,0,0", "wait", "cards", ca=ca.parent / "other.pem")
    assert out[0][0][0] == "0" and "secure connection" in out[0][0][3], out
    # A map from the page is installed without asking for it again, and is known from then on. Nothing is kept of a page that was closed.
    out, left, asks = page("start,,0,0,0", "wait", f"want,{song[0]}", "wait", "cards", "end", "wait", "cards", "start,,0,0,0", "wait", "cards", "end", "wait")
    assert out[0][1][0][4].startswith("bsd_additive_") and out[1] == (["0", "0", "0", ""], []) and out[2][1][0][4] == out[0][1][0][4] and not any("/maps/hash" in a for a in asks), (out, asks)
    out, _, _ = page("start,,0,0,0", "wait", "cards")  # The next start of the game.
    assert [c[4] for c in out[0][1]].count("") == 19 and out[0][1][0][4], out
    # While a map is on its way, searches, pages and covers go on. Both can also begin at the same moment.
    hold[f"/{other[0]}.zip"] = 1.5
    maps[0] = card("aa0", other[0], "On its way")
    put(f"/{other[0]}.jpg", picture(b"\0\0\x09", b"\xc8\x64\0"), host=FILES), put(q(0), {"docs": maps[:20]}), put(f"/maps/hash/{other[0]}", maps[0])
    out, _, asks = page(f"want,{other[0]}", "start,,0,0,0", "found", "more", "found", "first,10", "found", "cards", "start,50,3,0,0", "found", "cards", "start,,0,0,0", "wait", "cards")
    assert [len(cards) for _, cards in out] == [26, 3, 20] and [c[4] for c in out[0][1][:1]] == [""] and out[2][1][0][4].startswith("bsd_additive_") and out[0][1][19][5] == color(19), (out, asks)
    hold.clear()
    return left


def certificates(folder):
    run = lambda *a: subprocess.run(["openssl", *a], cwd=folder, check=True, capture_output=True)
    for name in ("ca", "other"):
        run("req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", f"{name}.key", "-out", f"{name}.pem", "-days", "2", "-subj", f"/CN=Test {name}")
    (folder / "names").write_text(f"subjectAltName=DNS:{API},DNS:{FILES}\n")
    run("req", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", "server.key", "-out", "server.csr", "-subj", "/CN=server")
    run("x509", "-req", "-in", "server.csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial", "-out", "server.pem", "-days", "2", "-extfile", "names")


@contextlib.contextmanager
def server(folder, replies, asked, hold):
    class Handler(http.server.BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def do_GET(self):
            asked.append(self.path), time.sleep(hold.get(self.path, 0))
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
    asked, hold, page_songs = [], {}, [named("From the page"), named("Beside the page")]

    def play(maps, ca="ca.pem", root=root):
        start = time.time()
        done = subprocess.run([runner, elf, root, *maps], capture_output=True, text=True, timeout=100, env={**os.environ, "ORB_TEST_PORT": str(port), "ORB_TEST_CA": str(work / ca)})
        lines = [line.split("\t") for line in done.stdout.splitlines()]
        assert lines and "no stand-in" not in done.stderr and "0 problems" in lines[-1][0], (done.returncode, done.stderr[-3000:], done.stdout)
        return {line[0]: line[1:] for line in lines[:-1]}, lines[-1][0], done.stderr, time.time() - start
    with server(work, replies, asked, hold) as port:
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
        page_songs = [(hash_of(song), song) for song in page_songs]
        for name, song in page_songs:
            put(FILES, f"/{name}.zip", 200, song)
        left = search(runner, elf, root, port, work / "ca.pem", replies, asked, hold, *page_songs)
        assert left <= 4, f"{left} MB are kept after the page was closed"
    most = max(int(line.split("up to ")[1].split(" MB")[0]) for line in first.splitlines() if "memory: up to" in line)
    return f"{sum(bool(level) for _, _, level, _ in fine)} of {len(fine)} maps became the same files as in the Manager in {seconds:.1f} s with up to {most} MB of memory, and {len(trouble) + 1} kinds of trouble are survived; the search finds, shows and installs"


if __name__ == "__main__":
    import sys
    print(check(Path(sys.argv[1]).resolve(), ROOT.parent / "Orbeats", Path(sys.argv[2]).resolve(), sys.argv[3:]))
