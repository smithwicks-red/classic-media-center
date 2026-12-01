"""(0.7c) HOST TEST ONLY: what Python's json module reads from the YouTube
fixtures, as plain lines for mc_test07c (ids, durations, ASCII titles,
tokens, the long URLs exactly).   gen_expect.py FIXDIR OUTDIR"""
import json, os, sys
F, O = sys.argv[1], sys.argv[2]


def txt(o):
    if not isinstance(o, dict):
        return ''
    if 'simpleText' in o:
        return o['simpleText']
    r = o.get('runs') or [{}]
    return r[0].get('text', '')


def dur(s):
    v = 0
    for p in s.split(':'):
        v = v * 60 + int(p)
    return v


def walk(o, path=()):
    if isinstance(o, dict):
        for k, v in o.items():
            yield path + (k,), v
            yield from walk(v, path + (k,))
    elif isinstance(o, list):
        for i, v in enumerate(o):
            yield path + (i,), v
            yield from walk(v, path + (i,))


for name in ('yt_s_web', 'yt_s_and_v', 'yt_s_and_c'):
    d = json.load(open(os.path.join(F, name + '.json'), encoding='utf-8'))
    hits, tok = [], ''
    for p, v in walk(d):
        if len(p) >= 4 and p[-1] in ('videoRenderer', 'compactVideoRenderer') and p[-3] == 'contents' \
                and p[-4] == 'itemSectionRenderer':
            if 'lengthText' not in v:
                continue
            t = txt(v.get('title'))
            hits.append('%s\t%d\t%s\t%s' % (v['videoId'], dur(txt(v['lengthText'])),
                                         t if t.isascii() and len(t) < 96 else '*',
                                         txt(v.get('publishedTimeText'))))
        if not tok and p and p[0] in ('contents', 'onResponseReceivedCommands', 'continuationContents'):
            if len(p) >= 4 and p[-1] == 'token' and p[-2] == 'continuationCommand':
                tok = v
            if len(p) >= 3 and p[-1] == 'continuation' and p[-2] == 'nextContinuationData':
                tok = v
    with open(os.path.join(O, 'exp_' + name + '.txt'), 'w') as f:
        f.write('%d\n%s\n' % (len(hits), tok))
        f.write('\n'.join(hits) + '\n')
for name in ('id1_pl_and', 'id1_pl_and2'):
    d = json.load(open(os.path.join(F, name + '.json'), encoding='utf-8'))
    f0 = d['streamingData']['formats'][0]
    with open(os.path.join(O, 'exp_' + name + '.txt'), 'w') as f:
        f.write('%d %d %d %s\n%s\n' % (f0['itag'], f0['width'], f0['height'], d['videoDetails']['lengthSeconds'], f0['url']))
