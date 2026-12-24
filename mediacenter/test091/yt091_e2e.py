"""(0.9.1) HOST TEST ONLY: YouTube's separate picture + sound, end to end through
mc05_host (the app's own mc_fetch / https_client / mc_frag / movie rewrite).
A local https server plays www.youtube.com with the answers recorded on 24 Dec
2026 through the OS 9 VM (fixtures/, address and signatures removed): ANDROID
gets no link at all, IOS_PRODUCER gets picture and sound separately. The media
are made here by ffmpeg (fragmented MP4 like YouTube's). The server can drop
the connection, answer 403, or send the wrong bytes.
usage: yt091_e2e.py HOSTDIR FRAG_TOOL BASEPORT PROXYPORT"""
import os, re, sys, subprocess, tempfile, time

HOST, TOOL, B, PP = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
BIN = os.path.join(HOST, 'build-asan', 'mc05_host')
W = tempfile.mkdtemp(prefix='mc091.')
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
    sh('openssl req -x509 -new -key ca.key -sha256 -days 30 -subj "/CN=mc091 test CA" '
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





import ssl, threading, json, urllib.parse, hashlib, struct
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
HERE = os.path.dirname(os.path.abspath(__file__))
WEB = open(os.path.join(HERE, '..', 'test07c', 'fixtures', 'yt_s_web.json'), encoding='utf-8').read()
PL = {n: json.load(open(os.path.join(HERE, 'fixtures', 'player_%s.json' % n), encoding='utf-8'))
      for n in ('android_sabr', 'ios_producer')}
VID = '74cnCRclywg'
UA = 'com.google.ios.youtubeproducer/0.147.945 (iPhone16,2; U; CPU iOS 18_3_2 like Mac OS X;)'
LOG, ERR, GETS, DUB = [], [], [], []
MEDIA = {}
ST = {}


def reset(**k):
    del LOG[:], ERR[:], GETS[:], DUB[:]
    ST.clear()
    ST.update(k)


def answer(client):
    if client != 'IOS_PRODUCER':
        return PL['android_sabr']
    j = json.loads(json.dumps(PL['ios_producer']))
    keep = []
    for f in j['streamingData']['adaptiveFormats']:
        if f['itag'] in MEDIA:
            f['contentLength'] = str(len(MEDIA[f['itag']]))
        f['url'] = re.sub(r'https://[^/]+/videoplayback', 'https://localhost:%d/videoplayback' % B, f['url']) \
            + '&t=%d&n=%d' % (f['itag'], LOG.count('IOS_PRODUCER'))
        if ST.get('noaudiolink') and f['itag'] in (139, 140):
            del f['url']
        if ST.get('silent') and f['itag'] in (139, 140):
            continue
        if ST.get('opus') and f['itag'] in (139, 140):
            f.update(itag=251, mimeType='audio/webm; codecs="opus"')
        if ST.get('upright') and f['itag'] in (134, 133, 160):
            f['width'], f['height'] = {134: (360, 640), 133: (240, 426), 160: (144, 256)}[f['itag']]
        if ST.get('dubs') and f['itag'] == 140:
            for i in range(ST['dubs']):
                g = json.loads(json.dumps(f))
                g['url'] += '&dub=%d' % i
                g['audioTrack'] = {'displayName': 'x%d' % i, 'id': 'l%d.3' % i, 'audioIsDefault': i == ST['dubs'] - 1}
                keep.append(g)
            continue
        keep.append(f)
    j['streamingData']['adaptiveFormats'] = keep
    return j


class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def js(self, code, t):
        b = t.encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_POST(self):
        b = json.loads(self.rfile.read(int(self.headers['Content-Length'])).decode('utf-8'))
        c = b['context']['client']
        if self.path.startswith('/youtubei/v1/search'):
            return self.js(200, WEB)
        LOG.append(c['clientName'])
        if c['clientName'] == 'IOS_PRODUCER':
            want = {'clientName': 'IOS_PRODUCER', 'clientVersion': '0.147.945', 'deviceMake': 'Apple',
                    'deviceModel': 'iPhone16,2', 'osName': 'iPhone', 'osVersion': '18.3.2.22D82', 'userAgent': UA,
                    'hl': 'en', 'timeZone': 'UTC', 'utcOffsetMinutes': 0}
            if c != want:
                ERR.append('client %r' % c)
            if self.headers.get('X-YouTube-Client-Name') != '92' or self.headers.get('User-Agent') != UA:
                ERR.append('headers %r' % dict(self.headers))
        if ST.get('retired') and c['clientName'] == 'IOS_PRODUCER':
            return self.js(400, '{"error":{"code":400}}')
        self.js(200, json.dumps(answer(c['clientName'])))

    def do_GET(self):
        q = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
        t, n = int(q['t'][0]), int(q['n'][0])
        d = MEDIA[t]
        rg = self.headers.get('Range')
        GETS.append((t, rg, n))
        DUB.append(q.get('dub', ['-'])[0])
        if self.headers.get('User-Agent') != UA:
            ERR.append('media UA %r' % self.headers.get('User-Agent'))
        lo, hi, code = 0, len(d) - 1, 200
        if rg:
            m = re.match(r'bytes=(\d+)-(\d*)', rg)
            lo, hi, code = int(m.group(1)), min(int(m.group(2) or hi), hi), 206
        if rg and ST.get('stale') and n < 2 and lo >= ST['stale']:
            return self.js(403, '')
        if rg and ST.get('dead') == t and lo > 0:
            return self.js(403, '')
        off = 1000 if rg and ST.get('wrong') and lo > 0 else 0
        self.send_response(code)
        self.send_header('Content-Type', 'video/mp4')
        self.send_header('Content-Length', str(hi - lo + 1))
        if code == 206:
            self.send_header('Content-Range', 'bytes %d-%d/%d' % (lo + off, hi + off, len(d)))
        self.end_headers()
        body = d[lo:hi + 1]
        if rg and ST.get('drop', 0) > 0 and len(body) > 200000:
            ST['drop'] -= 1
            body = body[:len(body) // 2 + 137]
            self.close_connection = True
        if rg and ST.get('corrupt') == t:
            i = body.find(b'trun')
            if i > 0:
                body = body[:i + 8] + b'\xff\xff\xff\xff' + body[i + 12:]
        try:
            if ST.get('slow'):
                for i in range(0, len(body), 65536):
                    self.wfile.write(body[i:i + 65536])
                    time.sleep(0.2)
            else:
                self.wfile.write(body)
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


def media():
    frag = '-movflags +dash+default_base_moof+global_sidx+frag_keyframe -brand iso6'
    for it, sz, kb in ((134, '640x360', 1500), (133, '426x240', 700), (160, '256x144', 250)):
        sh('ffmpeg -loglevel error -f lavfi -i testsrc2=size=%s:rate=25:duration=40 -c:v libx264 -profile:v main '
           '-bf 2 -g 125 -pix_fmt yuv420p -b:v %dk -minrate %dk -maxrate %dk -bufsize %dk %s v%d.mp4'
           % (sz, kb, kb, kb, kb, frag, it))
        MEDIA[it] = open(os.path.join(W, 'v%d.mp4' % it), 'rb').read()
    sh('ffmpeg -loglevel error -f lavfi -i sine=frequency=440:sample_rate=44100:duration=40 -c:a aac -b:a 128k -ac 2 '
       '-movflags +dash+default_base_moof+global_sidx -frag_duration 10000000 a140.mp4')
    MEDIA[140] = open(os.path.join(W, 'a140.mp4'), 'rb').read()


def movies(ext='.mov'):
    return sorted(os.path.join(dp, f) for dp, dn, fs in os.walk(os.path.join(W, 'run%02d' % RUN[0])) for f in fs
                  if f.endswith(ext) and 'Downloads' in dp)


def packets(path, s):
    p = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-map', '0:%s' % s, '-c', 'copy', '-f', 'framemd5', '-'],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return [x.split(',')[-1].strip() for x in p.stdout.decode().splitlines() if x and x[0] != '#']


def good(path, itag, audio=True):
    """the movie holds exactly the packets of the halves (video: plus the
    one-byte tail samples of the B-frame rewrite), nothing else changed"""
    d = open(path, 'rb').read()
    a = MEDIA[140] if audio else b''
    n = 8 + len(MEDIA[itag]) + len(a)
    if d[:8] != struct.pack('>I', n) + b'mdat' or d[8:n] != MEDIA[itag] + a or d[n + 4:n + 8] != b'moov':
        return 'layout'
    if struct.unpack('>I', d[n:n + 4])[0] != len(d) - n or b'mvex' in d[n:] or b'rdly' not in d[n:]:
        return 'moov'
    v0, v1 = packets(os.path.join(W, 'v%d.mp4' % itag), 'v'), packets(path, 'v')
    if len(v0) != 1000 or v1[:1000] != v0 or not 1 <= len(v1) - 1000 <= 16:
        return 'video %d %d' % (len(v0), len(v1))
    if audio and packets(path, 'a') != packets(os.path.join(W, 'a140.mp4'), 'a'):
        return 'audio'
    return ''


def main():
    certs()
    media()
    srv = start_server()
    S = 'source youtube'
    cfg = os.path.join(W, 'cfg')
    open(cfg, 'w').write('api_base=https://localhost:%d\nmedia_host_suffix=localhost\nretry_secs=0\n' % B)
    G4 = {'MC_YT_CONFIG': cfg, 'MC_DECODER_LEVEL': '1'}
    G3 = dict(G4, MC_CPU_G3='1', MC_CPU_MHZ='900')
    try:
        reset()
        o, rc, san = run(['popeye', S, 'list'], G4)
        ok(LOG == ['ANDROID', 'IOS_PRODUCER'] and has(o, r'^Asking YouTube another way') and not ERR and not san,
           'S1 ANDROID gives no link: IOS_PRODUCER is asked at once, exact client strings %s %s' % (LOG, ERR[:1]))
        ok(has(o, r'^FILES 3 ' + VID) and all(has(o, r'name=%s-%d\.mp4' % (VID, t)) for t in (134, 133, 160)),
           'S1 the list offers 360p, 240p, 144p')

        reset()
        o, rc, san = run(['popeye', S], G4, timeout=120)
        mv = movies()
        ok(has(o, r'^RESULT rc=0 mode=1 ') and not san and not ERR and len(mv) == 1
           and mv[0].endswith('%s-134.mov' % VID), 'S2 G4: Play takes 360p, downloads and opens it %s %s' % (mv, ERR[:1]))
        why = good(mv[0], 134) if mv else 'none'
        ok(why == '', 'S2 every picture and sound packet is in the movie, untouched; tables rewritten %s' % why)
        probe = [g for g in GETS if g[1] is None]
        ok(len(probe) == 1 and all(re.match(r'bytes=\d+-\d+$', g[1]) for g in GETS if g[1])
           and max(int(g[1].split('-')[1]) - int(g[1][6:].split('-')[0]) for g in GETS if g[1]) < 4 << 20,
           'S2 every media GET but the header probe asks for a closed range of at most 4 MB')
        ok(sum(g[0] == 134 and g[1] is not None for g in GETS) == -(-len(MEDIA[134]) // (4 << 20)) >= 2,
           'S2 ... and none is asked twice')

        reset()
        o, rc, san = run(['popeye', S], G3, timeout=120)
        mv = movies()
        ok(has(o, r'^RESULT rc=0 mode=1 ') and not san and len(mv) == 1 and mv[0].endswith('-133.mov')
           and good(mv[0], 133) == '', 'S3 G3 900 MHz: Play takes 240p %s' % mv)

        reset(drop=3)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        mv = movies()
        ok(has(o, r'^RESULT rc=0 ') and not san and mv and good(mv[0], 134) == '' and has(o, r'going on from byte \d+'),
           'S4 three dropped connections: it goes on from the same byte; the movie is whole')

        reset(stale=4 << 20)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        mv = movies()
        ok(has(o, r'^RESULT rc=0 ') and not san and mv and good(mv[0], 134) == '' and LOG.count('IOS_PRODUCER') == 2
           and LOG.count('ANDROID') == 1, 'S5 links expire mid-film (403): fresh links, same client, the film goes on %s' % LOG)

        reset(dead=134)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        ok(has(o, r'^RESULT rc=-1 .*msg=The server answered 403\.$') and not san and not movies() and not movies('.part'),
           'S6 403 for good: a plain message, no partial file left')

        reset(wrong=1)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        ok(has(o, r'^RESULT rc=-1 .*msg=The server sent a different part') and not san and not movies('.part'),
           'S7 the wrong bytes are refused, nothing is left')

        reset(corrupt=134)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        ok(has(o, r'^RESULT rc=-1 .*msg=(A fragment|The film has too many)') and not san and not movies('.part'),
           'S8 a damaged fragment is refused, nothing is left')

        reset(noaudiolink=1)
        o, rc, san = run(['popeye', S, 'list'], G4)
        ok(has(o, r'^RESULT rc=-1 .*msg=YouTube gave no direct link for this video\. Try again later\.$') and not san
           and LOG == ['ANDROID', 'IOS_PRODUCER'], 'S9 sound without a link: refused, not played silent %s' % LOG)

        reset(silent=1)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        mv = movies()
        ok(has(o, r'^RESULT rc=0 ') and not san and mv and good(mv[0], 134, False) == '', 'S10 a film that has no sound plays')

        open(cfg + '2', 'w').write(open(cfg).read() + 'fallback_client_name=\n')
        reset()
        o, rc, san = run(['popeye', S, 'list'], dict(G4, MC_YT_CONFIG=cfg + '2'))
        ok(LOG == ['ANDROID'] and has(o, r'^RESULT rc=-1 .*msg=YouTube gave no direct link') and not san,
           'S11 fallback switched off in the settings file')

        reset()
        o, rc, san = run(['popeye', S, 'file 2'], G4, timeout=120)
        mv = movies()
        ok(has(o, r'^RESULT rc=0 ') and mv and not san, 'S12 a chosen row plays %s' % [os.path.basename(x) for x in mv])

        reset(upright=1)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        mv = movies()
        ok(has(o, r'^RESULT rc=0 ') and mv and mv[0].endswith('-134.mov'), 'S14 an upright film (360x640): 360p, not 144p')

        open(cfg + '3', 'w').write(open(cfg).read().replace('retry_secs=0', 'retry_secs=1'))
        reset(retired=1)
        o, rc, san = run(['popeye', S, 'list'], dict(G4, MC_YT_CONFIG=cfg + '3'), timeout=60)
        ok(LOG == ['ANDROID', 'IOS_PRODUCER'] * 3 and has(o, r'retrying in 1 s') and not san
           and has(o, r'^RESULT rc=-1 .*msg=YouTube gave no direct link'),
           'S15 the second client answers 400: ANDROID keeps its two pauses and retries %s' % LOG)

        reset(dubs=9)
        o, rc, san = run(['popeye', S], G4, timeout=120)
        ok(has(o, r'^RESULT rc=0 ') and set(DUB) == {'-', '8'} and not san, 'S16 nine sound tracks: the default one, last in the list %s' % set(DUB))

        reset(opus=1)
        o, rc, san = run(['popeye', S, 'list'], G4)
        ok(has(o, r'^RESULT rc=-1 .*msg=YouTube gave no direct link'), 'S17 only Opus sound: refused, not played silent')

        reset()
        o, rc, san = run(['popeye', S], dict(G4, MC_FAIL_REORDER='1'), timeout=120)
        ok(has(o, r'^RESULT rc=-1 .*msg=Not enough memory') and not movies() and not movies('.part') and not san,
           'S18 no memory for the B-frame tables: refused, no scrambled film kept')

        big = MEDIA[134]
        MEDIA[134] = big + struct.pack('>I', 34 << 20) + b'free' + bytes((34 << 20) - 8)
        reset()
        o, rc, san = run(['popeye', S], G4, timeout=120)
        ok(has(o, r'^CONFIRM needed: ') and has(o, r'^RESULT rc=-1 ') and not any(g[1] for g in GETS) and not san,
           'S13 more than 32 MB: asks first, fetches nothing')
        MEDIA[134] = big
    finally:
        srv.shutdown()
    print('mc091 YouTube split e2e: %d passed, %d failed' % (PASS, FAIL))
    sys.exit(1 if FAIL else 0)


main()
