"""(0.7c) HOST TEST ONLY: provider "youtube" end to end through mc05_host
(the app's mc_fetch / https_client POST / moov verdict / stream / proxy
code). A local https server plays www.youtube.com (POST /youtubei/v1/search
and /player: it CHECKS method, headers and the JSON body of every call) and
googlevideo: the REAL recorded answers (test07c/fixtures) are served with
the googlevideo host rewritten to localhost:BASEPORT (the signed URL stays
~1110 chars: longer than the old 1024 caps), and /videoplayback serves a
small real H.264 Main MP4 with B-frames + AAC (ffmpeg, moov first) as
"itag 18", with Range.
usage: yt_e2e.py HOSTDIR CLIPDIR BASEPORT PROXYPORT"""
import os, re, sys, subprocess, tempfile, time

HOST, CLIPS, B, PP = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
BIN = os.path.join(HOST, 'build-asan', 'mc05_host')
W = tempfile.mkdtemp(prefix='mc07c.')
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
    sh('openssl req -x509 -new -key ca.key -sha256 -days 30 -subj "/CN=mc07c test CA" '
       '-addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign" -out ca.pem')
    sh('openssl x509 -in ca.pem -outform DER -out ca.der')
    for n, how in (('srv', 'ca'), ('self', 'self')):
        sh('openssl ecparam -name prime256v1 -genkey -noout -out %s.key' % n)
        sh('openssl req -new -key %s.key -subj "/CN=localhost" -out %s.csr' % (n, n))
        open(os.path.join(W, n + '.ext'), 'w').write(
            'subjectAltName=DNS:localhost,DNS:gv2.localhost,IP:127.0.0.1\nbasicConstraints=CA:FALSE\n'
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




import ssl, threading, json, urllib.parse, copy
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
FIX = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fixtures')


def fx(n):
    return open(os.path.join(FIX, n), encoding='utf-8').read()


WEB = fx('yt_s_web.json')
PL = {'and': fx('id1_pl_and.json'), 'avr60': fx('id1_pl_avr60.json'), 'ios': fx('id1_pl_ios.json')}
BODY_AND = fx('id1_body_and.json').strip()
GV = re.compile(r'https://[a-z0-9.-]+\.googlevideo\.com/')
PUA = 'com.google.android.youtube/21.26.364 (Linux; U; Android 11) gzip'
LOG, ERR = [], []
UAS = []
STATE = {'stale': 0, 'retry': 0, 'pver': '21.26.364'}
MP4 = [b'']


def one_hit(vid):
    d = json.loads(WEB)
    sec = d['contents']['twoColumnSearchResultsRenderer']['primaryContents']['sectionListRenderer']['contents']
    items = sec[0]['itemSectionRenderer']['contents']
    v = copy.deepcopy([x for x in items if 'videoRenderer' in x][0])
    v['videoRenderer']['videoId'] = vid
    sec[0]['itemSectionRenderer']['contents'] = [v] if vid else []
    return json.dumps(d)


SEARCH = {'popeye cartoon': None, 'login test': 'LOGINreq001', 'sabr test': 'IOSsabr0001',
          'stale test': 'STALEvideo1', 'nothing': '',
          'redirect test': 'REDIRvideo01', 'redirect bad': 'REDIRbad0001',
          'retry test': 'RETRYvideo01'}


class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def send_json(self, code, body):
        b = body.encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', 'application/json; charset=UTF-8')
        self.send_header('Content-Length', str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        n = int(self.headers.get('Content-Length', '0'))
        raw = self.rfile.read(n)
        LOG.append('POST ' + self.path)
        try:
            b = json.loads(raw.decode('utf-8'))
        except ValueError:
            ERR.append('body not JSON: %r' % raw[:80])
            return self.send_json(400, '{"error":{"code":400}}')
        if self.headers.get('Content-Type') != 'application/json':
            ERR.append('Content-Type %r' % self.headers.get('Content-Type'))
        cl = b.get('context', {}).get('client', {})
        if u.query != 'prettyPrint=false':
            ERR.append('query %r' % u.query)
        if u.path == '/youtubei/v1/search':
            if cl.get('clientName') != 'WEB' or self.headers.get('X-YouTube-Client-Name') != '1' \
                    or self.headers.get('X-YouTube-Client-Version') != '2.20260708.00.00' \
                    or 'Chrome/138' not in self.headers.get('User-Agent', ''):
                ERR.append('search headers/client %r %r' % (cl, dict(self.headers)))
            q = b.get('query')
            if q == 'garbage':
                return self.send_json(200, '{"error":{"code":400,"message":"x"}}')
            if q not in SEARCH:
                ERR.append('unexpected query %r' % q)
                return self.send_json(200, one_hit(''))
            return self.send_json(200, WEB if SEARCH[q] is None else one_hit(SEARCH[q]))
        if u.path == '/youtubei/v1/player':
            vid = b.get('videoId', '')
            LOG.append('PLAYER ' + vid)
            want = BODY_AND.replace('"1NlPCBFgzSY"', json.dumps(vid)).replace('"21.26.364"', '"%s"' % STATE['pver'])
            ua = PUA.replace('21.26.364', STATE['pver'])
            want = want.replace(PUA, ua)
            if raw.decode('utf-8') != want:
                ERR.append('player body %r' % raw[:300])
            if self.headers.get('X-YouTube-Client-Name') != '3' or self.headers.get('User-Agent') != ua \
                    or self.headers.get('X-YouTube-Client-Version') != STATE['pver']:
                ERR.append('player headers %r' % dict(self.headers))
            key = {'LOGINreq001': 'avr60', 'IOSsabr0001': 'ios'}.get(vid, 'and')
            if vid == 'RETRYvideo01':               # (M70-F4) SABR-only twice, then OK
                STATE['retry'] += 1
                if STATE['retry'] <= 2:
                    key = 'ios'
            t = GV.sub('https://localhost:%d/' % B, PL[key])
            if vid in ('REDIRvideo01', 'REDIRbad0001'):
                t = t.replace('/videoplayback?', '/videoplayback?mcredir=%s&' % ('1' if vid == 'REDIRvideo01' else '9'))
            if vid == 'STALEvideo1':
                STATE['stale'] += 1
                if STATE['stale'] == 1:
                    t = t.replace('/videoplayback?', '/videoplayback?mcstale=1&')
            return self.send_json(200, t)
        ERR.append('POST to %s' % u.path)
        self.send_json(404, '{}')

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        LOG.append('GET %s %d' % (u.path, len(self.path)))
        if u.path != '/videoplayback':
            ERR.append('GET %s' % u.path)
            return self.send_json(404, '{}')
        UAS.append(self.headers.get('User-Agent', ''))      # (M70-F3)
        host = self.headers.get('Host', '')
        if 'mcredir=' in u.query and not host.startswith('gv2.'):       # (M70-F4) googlevideo 302
            LOG.append('302 ' + host)
            loc = ('https://gv2.localhost:%d/' % B if 'mcredir=1' in u.query else 'https://evil.example/') \
                + self.path.lstrip('/') + '&redirect_counter=1'
            self.send_response(302)
            self.send_header('Location', loc)
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        if 'mcredir=' in u.query:
            LOG.append('SERVED2 ' + host)
        if 'mcstale=1' in u.query:
            LOG.append('403')
            return self.send_json(403, '')
        if 'sig=' not in u.query or 'expire=' not in u.query:
            ERR.append('media URL lost its signature')
        d = MP4[0]
        total = len(d)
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
        try:
            self.wfile.write(d[lo:hi + 1])
        except (BrokenPipeError, ConnectionError):
            pass


def start_server():
    srv = ThreadingHTTPServer(('127.0.0.1', B), H)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(os.path.join(W, 'srv.pem'), os.path.join(W, 'srv.key'))
    srv.socket = ctx.wrap_socket(srv.socket, server_side=True)
    srv.daemon_threads = True
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


def make_mp4():
    p = os.path.join(W, 'itag18.mp4')
    sh('ffmpeg -loglevel error -f lavfi -i testsrc=size=480x360:rate=25 -f lavfi -i sine=frequency=440:sample_rate=44100 '
       '-t 6 -c:v libx264 -profile:v main -level 2.1 -bf 2 -pix_fmt yuv420p -g 50 -c:a aac -b:a 64k '
       '-movflags +faststart -shortest %s' % p)
    MP4[0] = open(p, 'rb').read()
    return p


def main():
    certs()
    make_mp4()
    srv = start_server()
    S = 'source youtube'
    cfg = os.path.join(W, 'Media Center YouTube')
    open(cfg, 'w').write('# test\napi_base=https://localhost:%d\nmedia_host_suffix=localhost\nretry_secs=1\nfallback_client_name=\n' % B)   # (0.9.1) second client: test091
    cfg2 = os.path.join(W, 'yt2.txt')
    open(cfg2, 'w').write('api_base=https://localhost:%d\rmedia_host_suffix=localhost\rfallback_client_name=\r'
                          'player_client_version=99.0.1\r'
                          'player_user_agent=com.google.android.youtube/99.0.1 (Linux; U; Android 11) gzip\r' % B)
    YT = {'MC_YT_CONFIG': cfg, 'MC_DECODER_LEVEL': '1'}
    try:
        o, rc, san = run(['popeye cartoon', S, 'list'], YT)
        ok(rc == 0 and has(o, r'^HOOK query=popeye cartoon \+list \+source youtube$') and has(o, r'^YTCONFIG 4 keys$'),
           'Y1 hook selects provider "youtube"; config file read')
        ok(has(o, r'^POST https://localhost:%d/youtubei/v1/search\?prettyPrint=false \(\d+ bytes\)$' % B)
           and has(o, r'^POST https://localhost:%d/youtubei/v1/player\?prettyPrint=false \(\d+ bytes\)$' % B)
           and not has(o, 'advancedsearch|archive.org'), 'Y1 POST search (WEB) then POST player (ANDROID); archive.org never asked')
        ok(has(o, r'SEARCH found=\d+ ') and has(o, r'^FILES 1 74cnCRclywg$')
           and has(o, r'^FILE 1 hint:plays-now mb=0\.0 fmt=h\.264 name=74cnCRclywg-18\.mp4 label=360p$'),
           'Y1 hit 1 = 74cnCRclywg; its one file = itag 18 (360p)')
        ok(has(o, r'^HIT 1 74cnCRclywg .+ \| [^|]+ \| \d+:\d\d$') and not has(o, r'^HIT 1 .*\| - \|'),
           'Y1 (M70-F4) the hook log names the channel and the length: %s' % re.findall(r'^HIT 1 .*$', o, re.M)[:1])
        ok(not san and not ERR, 'Y1 server saw the right methods/headers/bodies; no sanitizer report %s' % ERR[:2])

        del LOG[:]
        o, rc, san = run(['popeye cartoon', S, 'file 1', 'stop 2'], YT, timeout=90)
        ok(has(o, r'Main H\.264, level 2\.1, 480x360') and has(o, r'^MARK 1 fact:plays-now$'),
           'Y2 itag 18 (Main, B-frames): the moov verdict passes with decoder 17d')
        ok(has(o, r'^RESULT rc=0 mode=2 ') and not san, 'Y2 https googlevideo media -> PROXY (mode 2)')
        gl = [int(x.split()[-1]) for x in LOG if x.startswith('GET /videoplayback')]
        ok(len(gl) >= 2 and min(gl) > 1024 and min(gl) == max(gl),
           'Y2 (M70-F6) EVERY googlevideo GET (probe AND proxy) carried the whole >1024-char URL: %s' % gl[:6])
        ok(has(o, r'/t/'), 'Y2 QuickTime gets the proxy\'s short token URL, not the 1.1 KB one')
        ok(len(UAS) >= 2 and all(x.startswith('com.google.android.youtube/') for x in UAS),
           'Y2 (M70-F3) the moov GET and the proxy GETs to googlevideo send the ANDROID player UA: %s' % sorted(set(UAS))[:2])
        ok(not ERR, 'Y2 server checks %s' % ERR[:2])

        o, rc, san = run(['popeye cartoon', S, 'file 1'], dict(YT, MC_DECODER_LEVEL='0'))
        ok(has(o, r'^RESULT rc=-1 .*msg=This video is Main profile') and not san,
           'Y3 Baseline-only decoder (v15): refused, Main profile')

        o, rc, san = run(['popeye cartoon', S, 'file 1', 'download'], YT, timeout=120)
        ok(has(o, r'^RESULT rc=0 mode=1 ') and not san, 'Y4 "Download first" -> DOWNLOAD (mode 1)')
        mi = MP4[0].find(b'mdat') - 4
        dl = [os.path.join(dp, f) for dp, dn, fs in os.walk(os.path.join(W, 'run%02d' % RUN[0])) for f in fs
              if f.endswith('.mov') and open(os.path.join(dp, f), 'rb').read()[mi:len(MP4[0])] == MP4[0][mi:]]
        ok(len(dl) == 1 and dl[0].endswith('Media Center Downloads/74cnCRclywg-18.mov'),
           'Y4 downloaded as "74cnCRclywg-18.mov"; its mdat = the served bytes (+ the moov rebuilt at the end) %s' % dl)

        o, rc, san = run(['popeye cartoon', S, 'file 1', 'stop 2'], dict(YT, MC_CPU_G3='1', MC_CPU_MHZ='400'), timeout=90)
        ok(has(o, r'G3 400 MHz: .*(too heavy|may stutter)') and has(o, r'^RESULT rc=0 mode=2 ') and not san,
           'Y5 G3 400: no lighter rendition exists: the G3 mark, then it plays')

        o, rc, san = run(['login test', S, 'list'], YT)
        ok(has(o, r"^RESULT rc=-1 .*msg=YouTube refused this video: Sign in to confirm you're not a bot$") and not san,
           'Y6 LOGIN_REQUIRED -> short LCD text, no dialog')
        o, rc, san = run(['sabr test', S, 'list'], YT)
        ok(has(o, r'^RESULT rc=-1 .*msg=YouTube gave no direct link for this video\. Try again later\.$') and not san,
           'Y7 SABR-only answer (IOS fixture) -> short LCD text')

        del LOG[:]
        STATE['stale'] = 0
        o, rc, san = run(['stale test', S, 'file 1', 'stop 2'], YT, timeout=90)
        ok('403' in LOG and LOG.count('PLAYER STALEvideo1') == 2 and has(o, r'refused \(403\): asking YouTube again'),
           'Y8 the media server answers 403: /player is asked again once')
        ok(has(o, r'^RESULT rc=0 mode=2 ') and not san, 'Y8 ... and the fresh URL plays')

        STATE['pver'] = '99.0.1'
        o, rc, san = run(['popeye cartoon', S, 'list'], dict(YT, MC_YT_CONFIG=cfg2))
        ok(has(o, r'^YTCONFIG 5 keys$') and has(o, r'^FILES 1 74cnCRclywg$') and not ERR,
           'Y9 config file: player client version/UA replaced without a rebuild (server checked) %s' % ERR[:1])
        STATE['pver'] = '21.26.364'

        # (M70-F4) googlevideo answers 302 to a second host: the proxy follows it
        subprocess.run("grep -q gv2.localhost /etc/hosts || echo '127.0.0.1 gv2.localhost' >> /etc/hosts", shell=True)
        del LOG[:]
        o, rc, san = run(['redirect test', S, 'file 1', 'stop 2'], YT, timeout=90)
        open('/tmp/y13.out', 'w').write(o)
        ok(any(x.startswith('302 localhost') for x in LOG) and any(x.startswith('SERVED2 gv2.localhost') for x in LOG),
           'Y13 the media server 302s to a second host and the proxy follows it %s' % LOG[-6:])
        ok(has(o, r'^RESULT rc=0 mode=2 ') and not san, 'Y13 ... still STREAM mode (proxy), no fall back to Download')
        ok(has(o, r'PREBUF \d+ bytes') and has(o, r'-> 206 bytes 0-\d+/\d+') and has(o, r'in RAM: QuickTime.s GET is answered'),
           'Y13 PREBUF through the redirect, then QuickTime\'s GET is answered from RAM (adoption)')
        ok(has(o, r'upstream 302 -> https://gv2\.localhost:\d+/'), 'Y13 the proxy logs the redirect')
        del LOG[:]
        o, rc, san = run(['redirect bad', S, 'file 1', 'stop 2'], YT, timeout=90)
        ok(not any(x.startswith('SERVED2') for x in LOG) and has(o, r'redirect refused: evil\.example') and not san,
           'Y14 a 302 to a host outside the media suffix is refused (never connected)')

        # (M70-F4) YouTube says no (SABR-only) twice, then OK: pause, ask again, play
        del LOG[:]
        STATE['retry'] = 0
        t0 = time.time()
        o, rc, san = run(['retry test', S, 'file 1', 'stop 2'], YT, timeout=120)
        ok(LOG.count('PLAYER RETRYvideo01') == 3 and has(o, r'YouTube said no; retrying in 1 s\.\.\.')
           and has(o, r'YouTube said no; retrying in 2 s\.\.\.') and time.time() - t0 >= 3,
           'Y15 SABR-only twice -> "YouTube said no; retrying in 1 s... / 2 s..." then the third /player answer plays %s' % LOG[-4:])
        ok(has(o, r'^RESULT rc=0 mode=2 ') and not san, 'Y15 ... and it streams')
        STATE['retry'] = -99                      # always SABR: gives up after 3 asks, short text
        del LOG[:]
        o, rc, san = run(['retry test', S, 'file 1'], YT, timeout=120)
        ok(has(o, r'^RESULT rc=-1 .*msg=YouTube gave no direct link') and not san,
           'Y15 still no after the retries: the same short refusal text')

        o, rc, san = run(['nothing', S, 'list'], YT)
        ok(has(o, r'^RESULT rc=-1 .*msg=Nothing found\.$') and not san, 'Y10 zero hits -> Nothing found.')
        o, rc, san = run(['garbage', S, 'list'], YT)
        ok(has(o, r'^RESULT rc=-1 .*msg=YouTube sent something that is not a search result\.$') and not san,
           'Y11 an error answer is refused with the provider text')
        ok(not ERR, 'Y12 no unexpected request at all %s' % ERR[:3])
    finally:
        srv.shutdown()
    print('mc07c YouTube e2e: %d passed, %d failed' % (PASS, FAIL))
    sys.exit(1 if FAIL else 0)


main()
