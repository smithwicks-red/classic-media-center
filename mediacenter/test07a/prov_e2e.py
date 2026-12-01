"""(0.7a) HOST TEST ONLY: provider 2 "fixture" end to end through mc05_host
(the app's mc_fetch/mc_stream/proxy code): a non-archive item goes through
registry -> canned search/item -> file choice (incl. the G3 lighter rule and
a resolve request) -> moov verdict -> stream / proxy / download.
Media come from tls18/host/mc02_server.py (/node/<ident>/<name>).
usage: prov_e2e.py HOSTDIR CLIPDIR BASEPORT PROXYPORT"""
import os, re, sys, subprocess, tempfile, time

HOST, CLIPS, B, PP = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
BIN = os.path.join(HOST, 'build-asan', 'mc05_host')
W = tempfile.mkdtemp(prefix='mc07a.')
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
    sh('openssl req -x509 -new -key ca.key -sha256 -days 30 -subj "/CN=mc07a test CA" '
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
    return out, p.returncode, san


def has(out, pat):
    return re.search(pat, out, re.M) is not None


def main():
    certs()
    srv = subprocess.Popen([sys.executable, '-I', os.path.join(HOST, 'mc02_server.py'), W, CLIPS, str(B)],
                           stdout=subprocess.PIPE, stderr=open(os.path.join(W, 'server.log'), 'w'))
    srv.stdout.readline()
    S = 'source fixture'
    try:
        o, rc, san = run(['fixture film', S, 'list'])
        ok(rc == 0 and has(o, r'^HOOK query=fixture film \+list \+source fixture$'), 'P1 hook selects provider "fixture"')
        ok(has(o, r'GET fixture:search \(canned\)') and has(o, r'GET fixture:item \(canned\)')
           and not has(o, r'advancedsearch|/metadata/'), 'P1 search + item canned, archive.org never asked')
        ok(has(o, r'^FILES 5 fx1$') and has(o, r'^FILE 1 hint:plays-now mb=0\.0 fmt=h\.264 name=fx1_240p\.mp4 label=240p$'),
           'P1 the fixture item lists 5 files')
        ok(not san, 'P1 no sanitizer report')

        o, rc, san = run(['fixture film', S, 'file 1'])
        ok(has(o, r'^RESULT rc=0 mode=0 ') and has(o, r'GET http://localhost:%d/node/httpok/fx1_240p\.mp4' % (B + 1)),
           'P2 file 1: its direct URL, plain http -> STREAM (mode 0)')
        ok(has(o, r'^MARK 1 fact:plays-now$') and not san, 'P2 verdict marks file 1 plays-now')

        o, rc, san = run(['fixture film', S, 'file 1', 'download'])
        ok(has(o, r'^RESULT rc=0 mode=1 ') and not san, 'P3 "Download first" -> DOWNLOAD (mode 1)')

        o, rc, san = run(['fixture film', S, 'file 2'], {'MC_DECODER_LEVEL': '0'})
        ok(has(o, r'^MARK 2 fact:needs-newer-decoder$') and has(o, r'^RESULT rc=-1 .*msg=This video is High profile')
           and not san, 'P4 file 2 (High), Baseline decoder: the moov verdict refuses it')

        o, rc, san = run(['fixture film', S, 'file 3', 'stop 2'], timeout=90)
        ok(has(o, r'^RESULT rc=0 mode=2 ') and has(o, r'https://localhost:%d/node/httpsonly/fx1_https\.mp4' % B),
           'P5 file 3: https-only chain -> PROXY (mode 2) through the local proxy')
        ok(not san and has(o, r'^EXIT'), 'P5 Stop ends streaming, exits clean')

        o, rc, san = run(['fixture film', S, 'file 5'])
        ok(has(o, r'resolving fx1_resolved\.mp4 \(fixture\)') and has(o, r'GET fixture:resolve \(canned\)')
           and has(o, r'/node/httpok/fx1_resolved\.mp4') and has(o, r'^RESULT rc=0 mode=0 '),
           'P6 file 5: resolve request gives the URL, then STREAM')

        o, rc, san = run(['fixture film', S, 'file 1'], {'MC_CPU_G3': '1', 'MC_CPU_MHZ': '100'})
        ok(has(o, r'G3 100 MHz: file 1 is too heavy; playing file 4') and has(o, r'^G3NOTE G3: playing the 160x112 H\.264 version\.$')
           and has(o, r'/node/httpok/fx1_112p\.mp4') and has(o, r'^RESULT rc=0 mode=0 '),
           'P7 G3 100 MHz: lighter sibling chosen via the provider (file 4)')

        o, rc, san = run(['fixture film', 'source nosuchsite', 'list'])   # (0.7c) youtube exists now
        ok(has(o, r'^RESULT rc=-1 .*msg=There is no such source\.$'), 'P8 unknown source refused')

        o, rc, san = run(['nothing', S, 'list'])
        ok(has(o, r'^RESULT rc=-1 .*msg=Nothing found\.$') and not has(o, 'searching every field'),
           'P9 no hits; no archive.org title->any retry (no MCP_F_SCOPES)')

        o, rc, san = run(['fixture film', S])
        ok(has(o, r'Item: Fixture film one \(fx1\)') and has(o, r'^RESULT rc=0 mode=0 '), 'P10 Play hit 1 (0.2 way): cand[0] streams')

        o, rc, san = run(['httpok'])
        ok(has(o, r'advancedsearch\.php') and has(o, r'^RESULT rc=0 mode=0 '), 'P11 without "source": archive.org as before')
    finally:
        srv.kill()
    print('mc07a provider e2e: %d passed, %d failed' % (PASS, FAIL))
    sys.exit(1 if FAIL else 0)


main()
