# Media Center 0.7a (m70a) -- source providers

Host-proved only (Linux: x86-64 ASan/UBSan + qemu-ppc). No UI change: the
app searches archive.org exactly as 0.6.1 (b26d). This job adds the seam
that Invidious/Piped, PeerTube and an experimental innertube provider
plug into (next jobs).

## Design
- **`McProvider`** (mc_provider.h): a const C89 vtable, one per site.
  - identity: `id` (MCP_ID_*), `key` ("archive", prefs/hook word), `name`,
    `flags` (MCP_F_SCOPES title-then-any retry, _HTTPS, _VIA_PROXY,
    _EXPIRING media URLs, _TEST), `max_h`, three user texts (bad answer,
    bad search, no item) so archive.org's sentences stay byte-identical.
  - search: `search_req(p, terms, scope, page, McReq*)` + `search_begin/
    feed/end(McSearch*)` (push parser, any chunk size).
  - item: `item_req(p, id, McReq*)` + `item_begin/feed/end(McMeta*)`
    (end codes as mc_meta_end: 0, -1 bad, -2 no item, -3 withdrawn).
  - optional second request per file: `resolve_req/resolve_feed/
    resolve_end` (Piped /streams, innertube /player, signature URLs).
  - `media_urls(p, id, m, cand, urls, max)`: the URLs TryCand tries.
  - optional `lighter(m, fi, mhz)` (G3 rule) and `allow_host(host)`
    (hosts the local https proxy may reach).
- **`McReq`**: `url`, `logq` (what "SEARCH q=" logs), `canned/cannedLen`
  (a body with no network: fixture, later parser unit tests), `headers`
  (reserved, NULL: mcf_get sends no extra headers yet; innertube needs
  headers + POST in HC_Request).
- **Model** (mc_core.h, provider-independent; archive.org leaves every new
  field 0/""): McHit + `author`, `dur_s`; McSearch + `more`, `prov`;
  McFile + `uoff` (direct URL in the pool), `kbps`, `itag`, `codec[5]`,
  `resolve` (+ existing name/title(label)/format/size/w/h/key/skey);
  McCand + `uoff`; McMeta + `prov`, `author`, `dur_s`, `upool/upoolMax/
  upoolLen`. The URL pool is **outside** McMeta (caller-owned; mcf_meta
  attaches a static 8 KB one, `MCP_UPOOL`) so McMeta stays under
  mc_test's 32000-byte guard (x86-64: 27408 -> 29104 bytes).
- **Registry** (mc_provider.c): archive.org is slot 0, always, and the
  default. `mcp_register / count / at / by_id / find / current / select`,
  `mcp_host_allowed` (OR over providers), prefs helpers
  `mcp_pref_line` ("source=archive") / `mcp_pref_parse`; hook word
  `source NAME` (McHook.source, mcf_hook_run selects it, logs
  " +source NAME" only when given). Not yet persisted by the app: the
  source pop-up job writes/reads the prefs line.
- Container: the `format` label still drives hints/ranks
  (mc_format_hint/rank): a new provider maps its codec to "h.264" /
  "MPEG4". The moov verdict and stream/download decision stay generic.

## What moved where
| 0.6.1 | 0.7a |
|---|---|
| mc_fetch.c `mcf_search`: mc_search_url2 + mc_search_query, mc_search_begin/end, archive texts, title->any retry | `P->search_req/begin/feed/end`, `P->msg_bad_search`, retry only with MCP_F_SCOPES (mc_prov_ia.c `IA_SearchReq`) |
| mc_fetch.c `mcf_meta`: mc_meta_url, mc_meta_begin/feed/end | `P->item_req` (`IA_ItemReq`), `mcp_item_begin` + `P->item_feed/end` |
| mc_fetch.c `mcf_get`: "...archive.org usually sends." | `Get1(.., badMsg)`; `GetReq` adds canned bodies |
| mc_fetch.c `TryCand`: mc_attempt_urls | `MediaUrls()` -> optional resolve, then `P->media_urls` (`IA_MediaUrls`) |
| mc_fetch.c `mcf_play_file`: mc_g3_lighter | `MetaProv(m)->lighter` |
| mc_fetch.c `OpenMeta`: "archive.org has no item by that name." | `mcp_current()->msg_no_item` |
| mc_stream.c `Allowed`, mc_proxy_ot.c `P_Allow`: archive.org / *.archive.org | `mcp_host_allowed` (archive.org's `IA_AllowHost`, same rule) |
| MediaCenter.c `DoSearch`: mc_search_url (empty-terms check) | `prov->search_req(.., MC_SCOPE_TITLE, ..)` |
The archive.org parsers themselves (Lucene query, advancedsearch and
/metadata JSON, ranks, servers/dir, film keys, URL attempts) stay in
mc_core.c, unchanged; nothing outside mc_prov_ia.c calls them any more
(except MediaCenter.c's mc_api_base/mc_dl_base hosts and the tests).

## Files
- NEW for the CodeWarrior project (Media Center target): **mc_provider.c**,
  **mc_prov_ia.c** (+ header mc_provider.h). guest/send_06.sh copies them.
- Host only (never in the project): test07a/mc_prov_fixture.c/.h,
  test07a/mc_test07a.c, test07a/prov_e2e.py, test07a/run_test07a.sh,
  test07a/cmp_e2e.py (artefact diff old vs new e2e workdirs).
- Build scripts: tls18/host/build_mc05.sh, build_mc02.sh and
  test05/run_mc05_unit.sh link the two new .c files; mc05_host.c registers
  the fixture when MC_FIXTURE_BASE is set (unset in the 0.6 e2e).
- run_all_06.sh step 6: `test07a/run_test07a.sh CLIPDIR` (unit 107 x86 +
  ppc, fixture e2e 16) on BASE_PORT+10 / PROXY_PORT+10.

## Known gaps for the next jobs
- McJson cuts strings at 255 chars: googlevideo URLs need a long-string
  sink into McMeta.upool before Invidious/Piped can store "url".
- MCP_UPOOL 8 KB = ~8 googlevideo URLs: keep formatStreams (progressive)
  only, or grow it.
- mcf_get sends no custom headers / POST (innertube).
- The app does not persist "source=" yet; UI placeholder text still says
  "Search the Internet Archive".
