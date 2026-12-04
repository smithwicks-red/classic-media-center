"""(0.7b) HOST TEST ONLY: provider "peertube" end to end through mc05_host
(the app's mc_fetch / moov verdict / stream / proxy code). A local https
server plays SepiaSearch AND the PeerTube instance: it serves the REAL
recorded answers (test07b/fixtures/pt_*.json) with the two real host names
rewritten to localhost:BASEPORT, and the MP4 files as the recorded 64 KB
heads (pt_360_head.bin, pt_144_head.bin) zero-padded to the true size, with
Range support (the zero boxes of the moov parse; see mc_test07b).
usage: pt_e2e.py HOSTDIR CLIPDIR BASEPORT PROXYPORT"""
import os, re, sys, subprocess, tempfile, time

HOST, CLIPS, B, PP = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
BIN = os.path.join(HOST, 'build-asan', 'mc05_host')
W = tempfile.mkdtemp(prefix='mc07b.')
PASS = FAIL = 0


def ok(c, msg):
    global PASS, FAIL
    if c:
        PASS += 1
    else:
        FAIL += 1
    print(('ok   ' if c else 'FAIL ') + msg)


def sh(cmd):
    subprocess.run(cmd, shell=True, cwd=W, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)


def certs():
    sh('openssl ecparam -name prime256v1 -genkey -noout -out ca.key')
    sh('openssl req -x509 -new -key ca.key -sha256 -days 30 -subj "/CN=mc07b test CA" '
       '-addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign" -out ca.pem')
    sh('openssl x509 -in ca.pem -outform DER -out ca.der')
    for n, how in (('srv', 'ca'), ('self', 'self')):
        sh('openssl ecparam -name prime256v1 -genkey -noout -out %s.key' % n)
        sh('openssl req -new -key %s.key -subj "/CN=localhost" -out %s.csr' % (n, n))
        open(os.path.join(W, n + '.ext'), 'w').write(
            'subjectAltName=DNS:localhost,IP:127.0.0.1\nbasicConstraints=CA:FALSE\n'
            'extendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\n')
        if how == 'self':
            sh('openssl x509 -req -in %s.csr -signkey %s.key -sha256 -days 30 -extfile %s.ext -out %s.pem' % (n, n, n, n))
        else:
            sh('openssl x509 -req -in %s.csr -CA ca.pem -CAkey ca.key -CAcreateserial -sha256 -days 30 '
               '-extfile %s.ext -out %s.pem' % (n, n, n))


RUN = [0]


def run(args, env=None, timeout=60):
    RUN[0] += 1
    d = os.path.join(W, 'run%02d' % RUN[0])
    os.makedirs(d)
    open(os.path.join(d, 'ctl.txt'), 'w').close()
    e = dict(os.environ)
    e.update({'MC_API': 'https://localhost:%d' % B, 'MC_DL': 'http://localhost:%d' % (B + 1),
              'MC_FIXTURE_BASE': 'http://localhost:%d' % (B + 1),
              'MC_HTTP_PORT': str(B + 1), 'MC_HTTPS_PORT': str(B), 'OUT_DIR': d,
              'FAKE_MAC_DIR': d, 'HOST_TEST_CA': os.path.join(W, 'ca.der'),
              'MC_CTL': os.path.join(d, 'ctl.txt'), 'MC_QT_EVENTS': os.path.join(d, 'qt.txt'),
              'MC_PROXY_PORT': str(PP),
              'ASAN_OPTIONS': 'detect_leaks=1', 'UBSAN_OPTIONS': 'print_stacktrace=1:halt_on_error=1'})
    e.update(env or {})
    p = subprocess.run([BIN] + args, env=e, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout)
    out = p.stdout.decode('latin-1')
    err = p.stderr.decode('latin-1')
    open(os.path.join(d, 'stdout.txt'), 'w').write(out)
    san = 'Sanitizer' in err or 'runtime error' in err
    if p.returncode not in (0, 1) or san:
        print('   [rc=%d] %s' % (p.returncode, err[-1500:].replace(chr(10), ' / ')))
    return out, p.returncode, san


def has(out, pat):
    return re.search(pat, out, re.M) is not None



import ssl, threading, json, urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
FIX = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fixtures')
SEARCH = open(os.path.join(FIX, 'pt_sepia_search.json'), encoding='utf-8').read()
VIDEO = open(os.path.join(FIX, 'pt_video_popeye_pres.json'), encoding='utf-8').read()
SIZES = {'1080': 142862091, '720': 62556016, '360': 25351121, '144': 12191001}
import struct


def make_head(n, total):
    # the recorded 64 KB, then zeros to the end of the moov (zero boxes parse),
    # then a real 'mdat' box header covering the rest (a valid MP4 for Download)
    d = open(os.path.join(FIX, 'pt_%s_head.bin' % n), 'rb').read()
    moov_end = 32 + struct.unpack('>I', d[32:36])[0]
    d = d + b'\0' * (moov_end - len(d))
    return d + struct.pack('>I4s', total - moov_end, b'mdat')


HEADS = {n: make_head(n, SIZES[n]) for n in ('360', '144')}
POP = '57340f77-6eba-4b6b-af3d-582ac2558149'
LOG = []


def rewrite(t):
    return t.replace('vod.newellijay.tv', 'localhost:%d' % B).replace('video.nstr.no', 'localhost:%d' % B)


class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def send_json(self, code, body):
        b = body.encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Content-Length', str(len(b)))
        self.end_headers()
        if self.command != 'HEAD':
            self.wfile.write(b)

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        LOG.append(self.path)
        if u.path == '/api/v1/search/videos':
            q = urllib.parse.parse_qs(u.query).get('search', [''])[0]
            d = json.loads(SEARCH)
            if 'president' in q:
                d['data'] = [x for x in d['data'] if x['uuid'] == POP]
            elif 'nothing' in q:
                d = {'total': 0, 'data': []}
            elif 'garbage' in q:
                d = {'error': 'x'}
            return self.send_json(200, rewrite(json.dumps(d)))
        if u.path.startswith('/api/v1/videos/'):
            if u.path.rsplit('/', 1)[1] == POP:
                return self.send_json(200, rewrite(VIDEO))
            return self.send_json(404, json.dumps({'status': 404, 'error': 'Video not found'}))
        m = re.match(r'^/static/web-videos/.*-(1080|720|360|144)\.mp4$', u.path)
        if m:
            res = m.group(1)
            total = SIZES[res]
            head = HEADS['144' if res == '144' else '360']
            lo, hi, code = 0, total - 1, 200
            rg = self.headers.get('Range')
            if rg:
                mm = re.match(r'bytes=(\d*)-(\d*)', rg)
                lo = int(mm.group(1) or 0)
                hi = min(int(mm.group(2)) if mm.group(2) else total - 1, total - 1)
                code = 206
            self.send_response(code)
            self.send_header('Content-Type', 'video/mp4')
            self.send_header('Accept-Ranges', 'bytes')
            self.send_header('Content-Length', str(hi - lo + 1))
            if code == 206:
                self.send_header('Content-Range', 'bytes %d-%d/%d' % (lo, hi, total))
            self.end_headers()
            if self.command == 'HEAD':
                return
            pos = lo
            try:
                while pos <= hi:
                    n = min(hi - pos + 1, 65536)
                    a = head[pos:pos + n] if pos < len(head) else b''
                    self.wfile.write(a + b'\0' * (n - len(a)))
                    pos += n
            except (BrokenPipeError, ConnectionError):
                pass
            return
        self.send_json(404, '{}')


def start_server():
    srv = ThreadingHTTPServer(('127.0.0.1', B), H)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(os.path.join(W, 'srv.pem'), os.path.join(W, 'srv.key'))
    srv.socket = ctx.wrap_socket(srv.socket, server_side=True)
    srv.daemon_threads = True
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


def main():
    certs()
    srv = start_server()
    S = 'source peertube'
    ID = 'localhost:%d/57340f77-6eba-4b6b-af3d-582ac2558149' % B
    PEER = {'MC_PT_SEARCH': 'https://localhost:%d' % B, 'MC_DECODER_LEVEL': '1'}
    try:
        o, rc, san = run(['popeye president', S, 'list'], PEER)
        ok(rc == 0 and has(o, r'^HOOK query=popeye president \+list \+source peertube$'), 'T1 hook selects provider "peertube"')
        ok(has(o, r'GET https://localhost:%d/api/v1/search/videos\?search=popeye\+president&start=0&count=25&nsfw=false' % B)
           and has(o, r'GET https://localhost:%d/api/v1/videos/57340f77-6eba-4b6b-af3d-582ac2558149' % B)
           and not has(o, 'advancedsearch|archive.org'), 'T1 SepiaSearch then the instance item request; archive.org never asked')
        ok(has(o, r'^FILES 4 ' + re.escape(ID) + '$'), 'T1 the item lists 4 files (HLS parts not listed)')
        ok(has(o, r'^FILE 1 hint:plays-now mb=136\.2 fmt=h\.264 name=52932815-1d7c-48b0-b74d-c631f6e8fc6f-1080\.mp4 label=1080p$')
           and has(o, r'^FILE 4 hint:plays-now mb=11\.6 fmt=h\.264 name=36b96bb4-60b1-49b3-8464-a5ebb4c520d6-144\.mp4 label=144p$'),
           'T1 file rows: name from fileUrl, label from resolution')
        ok(not san, 'T1 no sanitizer report')

        o, rc, san = run(['popeye president', S, 'file 3', 'stop 2'], PEER, timeout=90)
        ok(has(o, r'GET https://localhost:%d/static/web-videos/b94971b4-8fb1-41c6-9dd0-3fff14c6f2de-360\.mp4' % B)
           and has(o, r'High H\.264, level 2\.1, 492x360') and has(o, r'^MARK 3 fact:plays-now$'),
           'T2 file 3 (360p High): the moov verdict passes with decoder 17d')
        ok(has(o, r'^RESULT rc=0 mode=2 ') and not san, 'T2 https media -> PROXY (mode 2), exactly as archive.org https')

        o, rc, san = run(['popeye president', S, 'file 3'], dict(PEER, MC_DECODER_LEVEL='0'))
        ok(has(o, r'^MARK 3 fact:needs-newer-decoder$') and has(o, r'^RESULT rc=-1 .*msg=This video is High profile') and not san,
           'T3 file 3 with the Baseline-only decoder (v15): refused, High profile')

        o, rc, san = run(['popeye president', S, 'file 4', 'download'], PEER, timeout=120)
        ok(has(o, r'High H\.264, level 1\.1, 198x144') and has(o, r'^RESULT rc=0 mode=1 ') and not san,
           'T4 file 4 (144p High) "Download first" -> DOWNLOAD (mode 1)')

        # (1.0) retune: at 400 MHz the 360p now predicts 12.9 fps painted of 24
        # (may stutter, plays itself); 300 MHz keeps it too heavy -> lighter()
        o, rc, san = run(['popeye president', S, 'file 3', 'stop 2'], dict(PEER, MC_CPU_G3='1', MC_CPU_MHZ='300'), timeout=90)
        ok(has(o, r'G3 300 MHz: file 3 is too heavy; playing file 4') and has(o, r'^G3NOTE G3: playing the 198x144 H\.264 version\.$')
           and has(o, r'-144\.mp4') and has(o, r'^RESULT rc=0 mode=2 ') and not san,
           'T5 G3 300: 360p is too heavy, lighter() plays the 144p')

        o, rc, san = run(['popeye president', S, 'stop 2'], PEER, timeout=90)
        ok(has(o, r'Trying b94971b4-8fb1-41c6-9dd0-3fff14c6f2de-360\.mp4')
           and has(o, r'^RESULT rc=0 mode=2 ') and not san, 'T6 "Play the item" (G4): cand[0] = 360p')
        ok(not has(o, r'Trying 52932815|Trying f3feabfb'), 'T6 no 1080p/720p tried first')

        o, rc, san = run(['popeye president', S, 'stop 2'], dict(PEER, MC_CPU_G3='1', MC_CPU_MHZ='500'), timeout=90)
        ok(has(o, r'Trying 36b96bb4-60b1-49b3-8464-a5ebb4c520d6-144\.mp4') and has(o, r'^RESULT rc=0 mode=2 ')
           and not san, 'T7 "Play the item" (G3 500): cand[0] = 144p')

        o, rc, san = run(['popeye', S, 'list'], PEER)
        ok(has(o, r'api/v1/videos/4ba21e69-2813-4242-b792-1f0301b2350c'), 'T8 hit 1 = Ali Baba on "instance" localhost; item request names uuid')
        ok(has(o, r'^RESULT rc=-1 .*msg=The server answered 404\.$'), 'T8 the instance answers 404 -> the existing HTTP-status text')

        o, rc, san = run(['nothing', S, 'list'], PEER)
        ok(has(o, r'^RESULT rc=-1 .*msg=Nothing found\.$') and not san, 'T9 zero hits -> Nothing found.')
        o, rc, san = run(['garbage', S, 'list'], PEER)
        ok(has(o, r'^RESULT rc=-1 .*msg=SepiaSearch sent something that is not a search result\.$') and not san,
           'T10 a non-SepiaSearch answer is refused with the provider text')
    finally:
        srv.shutdown()
    print('mc07b PeerTube e2e: %d passed, %d failed' % (PASS, FAIL))
    sys.exit(1 if FAIL else 0)


main()
