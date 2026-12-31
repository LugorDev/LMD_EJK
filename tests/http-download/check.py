"""Windows integration check for a local LugormodJK build and LugorDev OpenJK."""
import argparse
import http.server
import io
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import time
import zipfile


def launch(root, program, home, options):
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    return subprocess.Popen(
        [str(root / program), "+set", "fs_basepath", str(root), "+set", "fs_homepath",
         str(home), "+set", "fs_game", "lugormod", "+set", "net_ip", "127.0.0.1",
         "+set", "logfile", "2"] + options.split(),
        cwd=root, startupinfo=startup, creationflags=subprocess.CREATE_NO_WINDOW)


def stop(process):
    if process.poll() is None:
        process.terminate()
    process.wait()


def run(root, client, pak, mode):
    home = root / mode
    udp = int(mode in ("fallback", "udp"))
    enabled = int(mode != "udp")
    redirect = mode in ("url", "bad", "abort", "fallback")
    port = "http://127.0.0.1:29490/paks/" if redirect else "29490"
    (pak.parent / "http-test.cfg").write_text(f'set sv_httpServerPort "{port}"\n')
    requests = []

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            requests.append(self.path)
            if mode == "fallback":
                self.send_error(404)
                return
            data = pak.read_bytes()
            if mode == "bad":
                buf = io.BytesIO()
                with zipfile.ZipFile(buf, "w") as archive:
                    archive.writestr("unexpected.txt", "wrong")
                data = buf.getvalue()
            self.send_response(200)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            if mode == "abort":
                self.wfile.write(data[:900])
                time.sleep(8)
                return
            self.wfile.write(data)

    server = launch(root, "openjkded.x86.exe", root / "server",
                    "+set net_port 29487 +set dedicated 1 +set sv_pure 0 +set sv_maxclients 4 "
                    f"+set sv_allowDownload {udp} +set sv_httpDownloads {enabled} "
                    "+exec http-test.cfg +map mp/ffa3")
    httpd = None
    try:
        if redirect:
            httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 29490), Handler)
            threading.Thread(target=httpd.serve_forever, daemon=True).start()
        time.sleep(3)
        assert server.poll() is None
        options = ("+set net_port 29488 +set cl_updateCheck 0 +set cl_downloadPrompt 0 "
                   "+set r_fullscreen 0 +set r_mode 3 +set s_initsound 0 +set com_maxfps 85 "
                   "+set cl_renderer rd-lugormodjk +set in_mouse 0 ")
        if mode == "off":
            options += "+set cl_allowDownload 0 "
        options += "+connect 127.0.0.1:29487"
        if mode == "abort":
            options += " +wait 155 +disconnect +wait 50 +quit"
        process = launch(root, client, home, options)
        try:
            log = home / "LugormodJK/qconsole.log"
            for _ in range(350):
                time.sleep(.1)
                text = log.read_text(errors="replace") if log.exists() else ""
                if process.poll() is not None or "CL_InitCGame:" in text or "ERROR:" in text:
                    break
            if redirect:
                assert requests == ["/paks/lugormod/zz_http_test.pk3"], requests
            files = list(home.rglob("zz_http_test*"))
            if mode in ("bad", "off", "abort"):
                assert not files, files
                assert {"bad": "incorrect pak checksum", "off": "missing some files",
                        "abort": "DISCONNECTED"}[mode] in text
            else:
                assert "CL_InitCGame:" in text
                assert len(files) == 1 and files[0].name == pak.name
                assert files[0].read_bytes() == pak.read_bytes()
            assert ("HTTP download:" in text) == (mode not in ("off", "udp"))
            assert ("retrying via UDP" in text) == (mode == "fallback")
            print(mode, "passed", flush=True)
        except AssertionError:
            print(text[-1200:])
            raise
        finally:
            stop(process)
    finally:
        stop(server)
        if httpd:
            httpd.shutdown()
            httpd.server_close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("base", "package", "client", "dedicated", "game"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("modes", nargs="*", default=["http", "url", "bad", "fallback", "abort", "off", "udp"])
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp) / "GameData"
        with zipfile.ZipFile(args.package) as archive:
            archive.extractall(tmp)
        (root / "base").mkdir(exist_ok=True)
        mod = root / "server/lugormod"
        mod.mkdir(parents=True)
        pak = mod / "zz_http_test.pk3"
        # Repack the local map only inside this temporary server. Its unique
        # checksum makes the server reference a pak the client doesn't have.
        for i in range(4):
            asset = args.base / f"assets{i}.pk3"
            shutil.copyfile(asset, root / "base" / asset.name)
            with zipfile.ZipFile(asset) as archive:
                for name in archive.namelist():
                    if name.lower() == "maps/mp/ffa3.bsp":
                        with zipfile.ZipFile(pak, "w", zipfile.ZIP_DEFLATED) as out:
                            out.writestr(name, archive.read(name))
                            out.writestr("test.txt", "HTTP test")
        assert pak.exists()
        shutil.copyfile(args.dedicated, root / "openjkded.x86.exe")
        shutil.copyfile(args.game, mod / "jampgamex86.dll")
        shutil.copyfile(args.client, root / args.client.name)
        for mode in args.modes:
            run(root, args.client.name, pak, mode)


if __name__ == "__main__":
    main()
