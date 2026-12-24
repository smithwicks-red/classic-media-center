# Media Center 0.9.1 -- YouTube without format 18

## Why
MC asked YouTube only as the ANDROID client and used only the combined 360p file
(format 18). On 24 Dec 2026, asked from Mac OS 9 through HTTPS Get, ANDROID gave **no link
at all** for either of 2 videos. IOS_PRODUCER 0.147.945 gave direct links for both, with or
without the device fields, but no format 18: only picture and sound separately, as
fragmented MP4 ("dash"), which QuickTime 6 cannot open. No JavaScript, cookies, visitorData
or PO token were sent. (Client idea: seen working in Destiouj/mac9tube; no code taken.)

Measured the same day: a whole-file GET ran at about 47 KB/s; the same file asked for with a
closed Range ran at about 5 MB/s. No 403 past 1 MB.

## What
- `mc_prov_yt.c`: `fallback_*` client (settings file keys: client_name, client_version,
  client_number, user_agent, sdk, os_name, os_version, device_make, device_model; an empty
  `fallback_client_name` turns it off) and `player_device_make/_model`. adaptiveFormats 134 / 133 /
  160 (360p / 240p / 144p H.264) + 140 (AAC-LC, the default track of a dubbed film).
  Play picks 360p; 240p on a G3 or with "smooth" order. An answer with format 18 is used
  exactly as in 0.9.
- `mc_frag.c/.h` (NEW: add to the CodeWarrior project): reads both files as they arrive and
  writes one ordinary moov. Tables live in temporary memory first (McfEnv.alloc_big).
- `mc_fetch.c`: SplitDownload: 'mdat' [picture][sound] + 'moov'; 4 MB ranges; goes on from the
  same byte after a dropped connection (4 tries without progress); fresh links once after a 403.
- `mc_reorder_failed`: a split film whose B-frame tables cannot be rewritten is refused, not
  saved in the wrong order.
- "only SABR streams, no direct file" is now "YouTube gave no direct link for this video. Try
  again later."

## Limits
- Such films are downloaded first; they do not stream yet.
- The known freeze with AAC sound is unchanged: the movie holds the same kind of AAC track.
- Over 32 MB (roughly 8 to 15 min of 360p) MC asks before downloading, as for any big film.

## Tests
`test091/run_test091.sh [../tls18/host]`, step 13 of run_all_10.sh. Fixtures: the two answers of
24 Dec 2026 with address, signatures and expiry removed; the media are made by ffmpeg.
Step 4 (syntax_mc06) needs an old 0.5u source that is not in this repository.

## Built and run in Mac OS 9.2.2 (UTM VM, 24 Dec 2026)
CodeWarrior Pro 8.3, projects copied to `Macintosh HD:mc091:G4/G3`, mc_frag.c added: 0 errors, the
two usual warnings (prf.c:44, errno in OTXTILib). G4 build: two YouTube films, 360p, downloaded,
joined and opened (24 MB in 4.6 s); one was played in QuickTime Player 6 before and after a jump
to 60%: 1,439 pictures shown, 0 decode errors, 25.6 fps on a 25 fps film. A second Play reused the
file. Internet Archive streaming unchanged. G3 build (on the VM's G4): chose 240p and opened it.
Not tested yet: any real Mac, sound by ear, films over 32 MB.
