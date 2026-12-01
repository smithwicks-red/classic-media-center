# Media Center 0.7b (m70b) -- PeerTube provider (host-proved only)

New: **mc_prov_pt.c** (add to the CodeWarrior Media Center target; guest/send_06.sh
copies it). Registered at startup by MediaCenter.c (`mcp_register(&mc_prov_peertube)`);
archive.org stays slot 0 / default. Select with the hook word `source peertube`
in a Media Center Query (mcf_hook_run), e.g. "popeye president / source peertube / list".

- Search: `https://sepiasearch.org/api/v1/search/videos?search=W&start=(page-1)*25&count=25&nsfw=false`
  (`mc_pt_search_base` replaces the host in tests). Hit id = `host[:port]/uuid`
  (host from the hit's `url`, else `account.host`); author = account.displayName
  (else channel); nsfw / isLive hits are dropped; more = start+25 < total.
- Item: `https://host/api/v1/videos/uuid`; `files[]` (also `webVideoFiles[]`):
  fileUrl (else fileDownloadUrl), resolution.id/label, size; only .mp4/.m4v,
  resolution > 0. streamingPlaylists[] (HLS, fragmented MP4 parts) are skipped.
  width from the item's aspectRatio; kbps = size*8/1000/duration; format "h.264",
  codec "avc1" (assumed: the moov decides; the recorded files are High profile,
  so they need decoder 17d, hint says so only when the decoder level is 1).
- Order (cand, "Play the item"): G4/unknown: tallest <= 480 lines first, then
  taller ones smallest first; G3: tallest file that mc_g3_verdict plays at the
  CPU MHz (144p on a 400/500 Pismo), then the rest. A heavier chosen file on a
  G3 goes through mc_g3_lighter as in 0.6.1 (one film = one key).
- allow_host: only hosts that an item request / its file URLs named (ring of 8).
- McJson and the 8 KB URL pool are unchanged (fileUrl ~90 chars; a >255-char
  URL is dropped, falling back to fileDownloadUrl).
- Tests: test07b/run_test07b.sh [CLIPDIR] (unit x86 ASan/UBSan + qemu-ppc;
  e2e with a local https server playing SepiaSearch + instance with the REAL
  recorded fixtures, hosts rewritten to localhost:PORT). run_all_06.sh step 7.
