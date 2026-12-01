# Media Center 0.7c (m70c) -- YouTube provider (host-proved only)

The first YouTube client native to Mac OS 9: YouTube's own innertube API,
no JavaScript, no cookies, no PO token, exactly the calls the OS 9 VM made
on 2026-11-27 (b27 M70 ID1/ID1B reports). Select with the hook word
`source youtube` in a "Media Center Query" (the source pop-up is a later job).

## New for the CodeWarrior project (Media Center target)
- **mc_prov_yt.c** (with mc_provider.h). guest/send_06.sh copies it.
- tls18/https_client.c/.h: the guest-proven ID1 version (POST, extra
  headers, deliver_errors, HC_URL_CAP 2048, HC_REQ_CAP 8192) + **HC_Result
  .final_url 1024 -> 2048** (a resumed GET of a googlevideo URL re-uses it).
  HTTPS Get (HTTPSGet.c) shares the files: rebuild it too.
- proxy/src/mc_proxy.h: MCP_URL_CAP 1024 -> 2048.

## Design
- Search: `POST {api_base}/youtubei/v1/search?prettyPrint=false`, WEB client
  (~340 KB answer). Hits = `itemSectionRenderer.contents[].videoRenderer`
  (also `compactVideoRenderer`: the ANDROID shapes parse with the same
  matcher, fallback only). Text = `X.simpleText` or `X.runs[0].text`.
  Hits without lengthText (live/upcoming) are dropped. Author = ownerText,
  else longBylineText, else shortBylineText. publishedTimeText/viewCountText
  kept per hit (`mc_yt_hit_published/views`, for the UI job).
  Next page: the continuation token (~850 chars WEB, ~570 ANDROID) of page N
  is kept (6 pages) for page N+1: body `{"context":..,"continuation":TOKEN}`.
  Page N+1 with no token = page 1 again. numFound = estimatedResults.
  mc_ui.c: "more" shows when YouTube gave a token (its pages hold ~20 hits).
- Item = `POST /youtubei/v1/player`, ANDROID client: body is byte-identical
  to the VM's id1_body_and.json. One McFile per `streamingData.formats[]`
  entry with a direct `url` and video/mp4 (itag 18 today): name
  `<id>-<itag>.mp4`, label qualityLabel, width/height, kbps from bitrate,
  size = contentLength (absent today: 0, the probe learns it), duration
  from lengthSeconds. adaptiveFormats are SABR-only: never used.
- Refusals (`MCP_ITEM_REFUSED`, new item_end code -4; OpenMeta shows
  `mcp_refusal()` on the LCD, never a dialog):
  "YouTube refused this video: <playabilityStatus.reason or status>"
  (e.g. "Sign in to confirm you're not a bot"), "...: only SABR streams, no
  direct file.", "...: its files need a signature (no direct link).",
  "...: live streams cannot be played.", "...: no playable file."
- Expiring URLs (MCP_F_EXPIRING): `resolve_req` asks /player again when the
  URL is older than url_max_age (5 h; less if expiresInSeconds-600 is
  smaller; clock = `mc_yt_clock`, the app sets TickCount/60) or when
  mc_fetch.c saw a 403 from the media server (TryCand: `mcp_mark_stale`,
  one retry per file). The new URL goes into the 16 KB pool (was 8 KB).
- Media: https on googlevideo -> the existing local proxy (mode 2) or
  Download, exactly as other https items. The 1.1 KB URL goes through the
  proxy's session-token form, so QuickTime sees `http://127.0.0.1:P/t/TOK/..`
  (short). Movie/download name = `<id>-<itag>` (NameSrc in mc_fetch.c,
  only for MCP_F_EXPIRING providers; every googlevideo URL ends in
  /videoplayback).
- allow_host: the api_base host and the googlevideo host of each URL issued
  (ring of 8), never a fixed *.googlevideo.com rule.
- G3: itag 18 is Main with B-frames: on a G3 400 the 0.6.1 budget says
  "158% of budget: too heavy (G3)" (480x360 25 fps); nothing lighter exists
  (adaptive = SABR only), so the mark is all we do.

## McJson (mc_core.c), opt-in, archive.org byte-identical
- `lsink/lsinkMax/lsinkLen`: every string value also copied whole into a
  caller buffer (the 1129-char URL, the tokens). j->str stays cut at 255.
- `deepSkip`: a container past the depth limit is skipped (YouTube nests
  39 deep) instead of failing. `deepMax`: limit up to MC_JSON_DEPTH (18);
  0 = the old 12 (mc_test's 13-deep rejection still holds).
- MC_URLMAX 1024 -> 2048 (McReq, attempt URLs, probe final_url).

## "Media Center YouTube" (text file beside the app, key=value per line,
CR, LF or CRLF; `#` comments; values may not contain `"`, `\` or control
characters; unknown keys ignored; the Log says how many were taken)
| key | built-in |
|---|---|
| api_base | https://www.youtube.com |
| player_client_name | ANDROID |
| player_client_version | 21.26.364 |
| player_client_number | 3 (X-YouTube-Client-Name) |
| player_user_agent | com.google.android.youtube/21.26.364 (Linux; U; Android 11) gzip |
| player_sdk | 30 (empty = no androidSdkVersion) |
| player_os_name / player_os_version | Android / 11 |
| search_client_name / search_client_version | WEB / 2.20260708.00.00 |
| search_client_number | 1 |
| search_user_agent | Mozilla/5.0 (Windows NT 10.0; Win64; x64) ... Chrome/138.0.0.0 Safari/537.36 |
| search_params | "" (e.g. EgIQAQ%3D%3D = videos only) |
| hl / gl | en / US |
| url_max_age | 18000 (seconds) |
When YouTube moves the ANDROID client on, change the version and UA
(yt-dlp's yt_dlp/extractor/youtube/_base.py has the current values).

## Tests: test07c/run_test07c.sh [CLIPDIR] (run_all_06.sh step 8)
- mc_test07c (x86-64 ASan/UBSan + qemu-ppc): WEB search (1-byte and 4 KB
  chunks) vs Python's json (ids, durations, ASCII titles, published, token);
  both ANDROID search fixtures streamed in 4 KB / 1000 B chunks (3.3 MB,
  bounded memory); player fixtures OK / OK 640x360 / LOGIN_REQUIRED / IOS
  SABR-only / UNPLAYABLE / cipher-only / junk; URLs equal Python's
  byte for byte; request bodies equal the VM's; config override; allow_host;
  stale/age re-request; the itag 18 heads' moov (Main L2.1 480x360; the
  second video's moov is 1.33 MB: Main L3.0 640x360).
- yt_e2e.py: local https server plays www.youtube.com (checks POST, path,
  query, Content-Type, X-YouTube-Client-*, User-Agent, the exact body) and
  googlevideo (real fixtures, host rewritten; ffmpeg 480x360 Main+B+AAC
  faststart MP4 as itag 18, Range): list, PROXY, v15 refusal, Download,
  G3 400, LOGIN_REQUIRED, SABR-only, 403 -> /player again -> plays, config
  file, zero hits, error answer.

## NEEDS GUEST
- The whole thing from the VM / Pismo (search, play, Download, the proxy
  with a real googlevideo URL bound to the Mac's IP).
- WEB continuation answer (page 2) shape: parsed per yt-dlp knowledge
  (onResponseReceivedCommands[0].appendContinuationItemsAction
  .continuationItems), never recorded.
- 1.33 MB moov (2632 s film): the proxy pre-buffer cap and the moov RAM on
  a Mac (it may download instead of stream).
- Non-ASCII search words: MacRoman bytes >= 0x80 are sent as '?'.
- CodeWarrior: stack use of the doubled MC_URLMAX buffers (TryCand ~2 KB
  more), gUrls 7 -> 14 KB static.
