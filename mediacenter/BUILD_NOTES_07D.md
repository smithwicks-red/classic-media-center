# Media Center 0.7b (m70g) -- Archive Collections + NASA providers (host-proved only)

New CodeWarrior files (add to the Media Center target; guest/send_06.sh copies them):
**mc_prov_iac.c**, **mc_prov_nasa.c**. MediaCenter.c registers both after YouTube
and reads the optional text file "Media Center Collections" beside the app.

## Sub-source API (mc_provider.h, for the UI job)
`McProvider.sub` (NULL = none; appended LAST in the struct, so all four older
initialisers got a trailing NULL). `McSubSource {count,name,key,select,current}`;
helpers `mcp_sub_count/name/key/select/current(p,...)`, `mcp_sub_select_key(p,key)`,
`mcp_sub_pref_line/parse` ("sub=<id>"). UI: show a second pop-up when
`mcp_sub_count(mcp_current()) > 1`, titles = `mcp_sub_name`, on pick call
`mcp_sub_select`; persist with the `source=` pref line. The words may be EMPTY for
"collections" (browse): its search_req then returns 0.

## Archive Collections ("source collections", "collection <id>")
Query = `collection:"<id>" AND title:(words) AND mediatype:movies` (title scope, then
every field if nothing, as archive.org); no words = `collection:"<id>" AND mediatype:movies`,
sort downloads desc. Parsers, /metadata, /download rule, lighter, allow_host = provider 1's.
Hook: `collection <id>` alone implies `source collections`; unknown id = "There is no such
collection." Built-in ids (from memory, NOT verified live): computerchronicles,
vintagecomputerfederation (?), computersandtechvideos (?), prelinger, classic_tv,
classic_cartoons, feature_films, newsandpublicaffairs, opensource_movies.
Override file: lines `id|Display name` (# comments, <=16 entries, id = letters digits _ . -);
no usable line = built-in table kept; a usable file REPLACES the table.

## NASA ("source nasa") -- shapes documented in mc_prov_nasa.c; ALL fixtures SYNTHETIC, NEEDS-GUEST
Assumed: items[].data[0].{nasa_id,title,center,date_created,media_type}, metadata.total_hits,
links[rel=next]; /asset/<id> items[].href list (http:// -> used as https://); renditions by name
suffix ~mobile/~small/~medium/~large/~orig with ASSUMED heights 270/360/540/720/1080; no sizes,
no title and no duration in the answers (title = nasa_id). Order: medium, small, mobile, large,
orig, .mov. Record real answers in the VM and replace test07d/fixtures/nasa_*.json.
Tests: test07d/run_test07d.sh [CLIPDIR]; run_all_06.sh step 9. Env for mc05_host:
MC_NASA_API, MC_NASA_HOST (test host), MC_COLLECTIONS (file).
