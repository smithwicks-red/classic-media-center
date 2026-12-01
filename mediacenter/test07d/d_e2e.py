"""(0.7d) HOST TEST ONLY: providers "collections" and "nasa" end to end through mc05_host
(the app's mc_fetch / moov verdict / stream / proxy code). A local https
server (port BASEPORT) plays archive.org's API and NASA's api+assets, a
plain http server (BASEPORT+1) plays archive.org's /download. The NASA
answers are SYNTHETIC (test07d/fixtures, documented shapes: NEEDS-GUEST),
hrefs rewritten to localhost:BASEPORT; the MP4 files are the recorded 64 KB
head of a real High-profile 360p film (pt_360_head.bin), zero-padded.
usage: pt_e2e.py HOSTDIR CLIPDIR BASEPORT PROXYPORT"""
import os, re, sys, subprocess, tempfile, time

HOST, CLIPS, B, PP = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
BIN = os.path.join(HOST, 'build-asan', 'mc05_host')
W = tempfile.mkdtemp(prefix='mc07d.')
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
    sh('openssl req -x509 -new -key ca.key -sha256 -days 30 -subj "/CN=mc07d test CA" '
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




import ssl, threading, json, urllib.parse, struct
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
FIX = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fixtures')
rd = lambda n: open(os.path.join(FIX, n), encoding='utf-8').read()
NSEARCH, NASSET, IASEARCH = rd('nasa_search_synth.json'), rd('nasa_asset_synth.json'), rd('ia_search.json')
TOTAL = 25351121
LOG = []


def make_head(total):
    d = open(os.path.join(FIX, 'pt_360_head.bin'), 'rb').read()
    moov_end = 32 + struct.unpack('>I', d[32:36])[0]
    d = d + b'\0' * (moov_end - len(d))
    return d + struct.pack('>I4s', total - moov_end, b'mdat')


HEAD = make_head(TOTAL)


def rewrite(t):
    return t.replace('http://images-assets.nasa.gov', 'https://localhost:%d' % B).replace(
        'https://images-assets.nasa.gov', 'https://localhost:%d' % B)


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

    def send_mp4(self):
        total = TOTAL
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
                a = HEAD[pos:pos + n] if pos < len(HEAD) else b''
                self.wfile.write(a + b'\0' * (n - len(a)))
                pos += n
        except (BrokenPipeError, ConnectionError):
            pass

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        qs = urllib.parse.parse_qs(u.query)
        LOG.append(self.path)
        if u.path == '/advancedsearch.php':
            q = qs.get('q', [''])[0]
            if 'nothing' in q:
                return self.send_json(200, '{"response":{"numFound":0,"start":0,"docs":[]}}')
            if 'collection:"' not in q:
                return self.send_json(200, '{"response":{"numFound":0,"start":0,"docs":[]}}')
            return self.send_json(200, IASEARCH)
        if u.path.startswith('/metadata/'):
            i = u.path.rsplit('/', 1)[1]
            return self.send_json(200, json.dumps({'server': 'localhost', 'dir': '/1/items/' + i,
                'metadata': {'title': 'Computer Chronicles ' + i},
                'files': [{'name': i + '.mp4', 'source': 'derivative', 'format': 'h.264',
                           'size': str(TOTAL), 'width': '492', 'height': '360'}]}))
        if u.path.startswith('/download/'):
            return self.send_mp4()
        if u.path == '/search':
            q = qs.get('q', [''])[0]
            d = json.loads(NSEARCH)
            if 'nothing' in q:
                d = {'collection': {'items': [], 'metadata': {'total_hits': 0}}}
            elif 'garbage' in q:
                d = {'error': 'x'}
            elif 'missing' in q:
                d['collection']['items'] = [{'data': [{'nasa_id': 'Missing_One', 'title': 'Gone', 'media_type': 'video'}]}]
            return self.send_json(200, rewrite(json.dumps(d)))
        if u.path.startswith('/asset/'):
            i = urllib.parse.unquote(u.path.split('/', 2)[2])
            if i == 'Apollo_11_Highlights':
                return self.send_json(200, rewrite(NASSET))
            return self.send_json(404, '{"reason":"Not found"}')
        if u.path.startswith('/video/') and u.path.endswith('.mp4'):
            return self.send_mp4()
        self.send_json(404, '{}')


def start_servers():
    srv = ThreadingHTTPServer(('127.0.0.1', B), H)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(os.path.join(W, 'srv.pem'), os.path.join(W, 'srv.key'))
    srv.socket = ctx.wrap_socket(srv.socket, server_side=True)
    srv.daemon_threads = True
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    s2 = ThreadingHTTPServer(('127.0.0.1', B + 1), H)
    s2.daemon_threads = True
    threading.Thread(target=s2.serve_forever, daemon=True).start()
    return srv, s2


def main():
    certs()
    srv, s2 = start_servers()
    ENV = {'MC_DECODER_LEVEL': '1', 'MC_NASA_API': 'https://localhost:%d' % B, 'MC_NASA_HOST': 'localhost'}
    try:
        # ---- Archive Collections ----
        o, rc, san = run(['ford', 'source collections', 'collection prelinger', 'list'], ENV)
        ok(rc == 0 and has(o, r'^HOOK query=ford \+list \+source collections \+collection prelinger$'),
           'C1 hook: source collections + collection prelinger')
        ok(has(o, r'GET https://localhost:%d/advancedsearch\.php\?q=collection%%3A%%22prelinger%%22\+AND\+title%%3A%%28ford%%29\+AND\+mediatype%%3Amovies&' % B)
           and has(o, r'SEARCH q=collection:"prelinger" AND title:\(ford\) AND mediatype:movies page=1'),
           'C1 the search is restricted to collection:"prelinger" (provider 1 query inside)')
        ok(has(o, r'^HIT 1 cc_ep1 Computer Chronicles - Episode 1') and has(o, r'GET https://localhost:%d/metadata/cc_ep1' % B)
           and has(o, r'^FILES 1 cc_ep1$') and not has(o, 'sepiasearch|nasa'), 'C1 hits via provider 1 parsing, item via /metadata')
        ok(not san, 'C1 no sanitizer report')

        o, rc, san = run(['apple', 'source collections', 'list'], ENV)
        ok(has(o, r'collection%3A%22computerchronicles%22'), 'C2 no collection line: the first table entry')
        o, rc, san = run(['apple', 'collection feature_films', 'list'], ENV)
        ok(has(o, r'\+source') is False and has(o, r'\+collection feature_films') and has(o, r'collection%3A%22feature_films%22'),
           'C3 "collection X" alone implies the collections source')
        o, rc, san = run(['apple', 'source collections', 'collection nonesuch', 'list'], ENV)
        ok(has(o, r'^RESULT rc=-1 .*msg=There is no such collection\.$') and not has(o, 'advancedsearch'),
           'C4 unknown collection refused before any request')
        ovr = os.path.join(W, 'Media_Center_Collections.txt')
        open(ovr, 'w').write('# mine\r\nclassic_tv|Classic TV\r\nmy-coll.2|Mine\r\nbad id|x\r\n')
        o, rc, san = run(['apple', 'source collections', 'collection my-coll.2', 'list'], dict(ENV, MC_COLLECTIONS=ovr))
        ok(has(o, r'^COLLECTIONS 2 entries$') and has(o, r'collection%3A%22my-coll\.2%22'), 'C5 override file: its ids replace the table')
        o, rc, san = run(['apple', 'source collections', 'collection prelinger', 'list'], dict(ENV, MC_COLLECTIONS=ovr))
        ok(has(o, r'no such collection'), 'C5 a built-in id that the override file dropped is gone')
        o, rc, san = run(['nothing', 'source collections', 'list'], ENV)
        ok(has(o, r'^RESULT rc=-1 .*msg=Nothing found\.$') and has(o, r'No title has all these words; searching every field')
           and has(o, r'\(nothing\) AND mediatype'), 'C6 zero hits: title scope then every field, as archive.org')
        o, rc, san = run(['ford', 'source collections', 'collection computerchronicles', 'file 1', 'stop 2'], ENV, timeout=90)
        ok(has(o, r'GET http://localhost:%d/download/cc_ep1/cc_ep1\.mp4' % (B + 1)) and has(o, r'^RESULT rc=0 ') and not san,
           'C7 media through provider 1\'s /download rule (plays)')
        o, rc, san = run(['ford', 'list'], ENV)
        ok(has(o, r'advancedsearch\.php\?q=%28ford|advancedsearch\.php\?q=title%3A') and not has(o, 'collection%3A'),
           'C8 without "source": plain archive.org as before')

        # ---- NASA ----
        o, rc, san = run(['apollo', 'source nasa', 'list'], ENV)
        ok(rc == 0 and has(o, r'^HOOK query=apollo \+list \+source nasa$'), 'N1 hook selects provider "nasa"')
        ok(has(o, r'GET https://localhost:%d/search\?q=apollo&media_type=video&page=1&page_size=25' % B)
           and has(o, r'GET https://localhost:%d/asset/Apollo_11_Highlights' % B) and not has(o, 'advancedsearch'),
           'N1 search then /asset/<nasa_id>')
        ok(has(o, r'^HIT 1 Apollo_11_Highlights Apollo 11 Highlights \| JSC, 1969 \| -$') and has(o, r'^FILES 5 Apollo_11_Highlights$'),
           'N1 hit line + 5 video files (srt/vtt/jpg/json/evil host dropped, ~orig.mov skipped since mp4s exist)')
        ok(has(o, r'^FILE 3 hint:plays-now .*fmt=h\.264 name=Apollo_11_Highlights~medium\.mp4 label=medium$'), 'N1 file row: medium')
        ok(not san, 'N1 no sanitizer report')
        o, rc, san = run(['apollo', 'source nasa', 'file 3', 'stop 2'], ENV, timeout=90)
        ok(has(o, r'GET https://localhost:%d/video/Apollo_11_Highlights/Apollo_11_Highlights~medium\.mp4' % B)
           and has(o, r'High H\.264, level 2\.1, 492x360') and has(o, r'^RESULT rc=0 mode=2 ') and not san,
           'N2 file 3 plays through the https proxy (mode 2), moov verdict passes with decoder 17d')
        o, rc, san = run(['apollo', 'source nasa', 'stop 2'], ENV, timeout=90)
        ok(has(o, r'Trying Apollo_11_Highlights~medium\.mp4') and has(o, r'^RESULT rc=0 mode=2 ')
           and not has(o, r'Trying Apollo_11_Highlights~orig'), 'N3 "Play the item": cand[0] = ~medium')
        o, rc, san = run(['apollo', 'source nasa', 'file 3'], dict(ENV, MC_DECODER_LEVEL='0'))
        ok(has(o, r'^RESULT rc=-1 .*msg=This video is High profile') and not san, 'N4 Baseline-only decoder: refused (High profile)')
        o, rc, san = run(['nothing', 'source nasa', 'list'], ENV)
        ok(has(o, r'^RESULT rc=-1 .*msg=Nothing found\.$') and not san, 'N5 zero hits -> Nothing found.')
        o, rc, san = run(['garbage', 'source nasa', 'list'], ENV)
        ok(has(o, r'^RESULT rc=-1 .*msg=NASA sent something that is not a search result\.$') and not san, 'N6 non-NASA answer refused')
        o, rc, san = run(['missing', 'source nasa', 'list'], ENV)
        ok(has(o, r'asset/Missing_One') and has(o, r'^RESULT rc=-1 .*msg=The server answered 404\.$'), 'N7 asset 404 -> the HTTP-status text')
        o, rc, san = run(['apollo', 'source nasa', 'list'], dict(ENV, MC_NASA_HOST='elsewhere'))
        ok(has(o, r'^RESULT rc=-1 ') and not san, 'N8 file hosts outside NASA\'s (and the test host) are not offered')
    finally:
        srv.shutdown()
        s2.shutdown()
    print('mc07d e2e: %d passed, %d failed' % (PASS, FAIL))
    sys.exit(1 if FAIL else 0)


main()
