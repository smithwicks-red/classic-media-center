/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_core.h -- portable core of Classic Media Center 0.1 (now 0.4)

    Strict C89. No Mac headers, no 64-bit types, no malloc: every
    structure here is a fixed-size block the caller owns (a static
    global on the Mac is fine; the largest, McMeta, is about 4 KB).
    Byte order never matters: multi-byte values are assembled by hand.

    Pieces:
      a. mc_search_url()      -- build the archive.org search URL
      b. McJson               -- a push (incremental) JSON scanner:
                                 feed it bytes as they arrive from the
                                 network, any chunk size, even 1 byte
         McSearch             -- search results -> {identifier,title}
      c. McMeta               -- /metadata/<id> -> ranked MP4 files,
                                 servers, dir
      d. mc_attempt_urls()    -- the list of URLs to try for a file
      e. mc_avc_profile()     -- profile/level/size from a 'moov'
         mc_avc_verdict()     -- may our decoder play it?
         (0.4) mc_set_decoder_level() -- what the installed decoder
                                 can do (Baseline only, or Main/High)
*/
#ifndef MC_CORE_H
#define MC_CORE_H

/* ---------------- sizes (all fixed) ---------------- */
#define MC_URLMAX      2048   /* (0.7c) was 1024 (= kMaxURL in H264Stream.c);
                                 googlevideo URLs are ~1130 chars. QuickTime
                                 never sees them: https goes through the
                                 proxy's short /t/TOKEN/ form */
#define MC_JSON_DEPTH  18     /* (0.7c) room per McJson; the limit is
                                 MC_JSON_DEPTH_STD unless McJson.deepMax
                                 says more (YouTube needs 14)          */
#define MC_JSON_DEPTH_STD 12  /* nesting deeper than this = error (or,
                                 with McJson.deepSkip, skipped)       */
#define MC_JSON_KEYMAX 32     /* keys are truncated to 31 chars      */
#define MC_JSON_STRMAX 256    /* strings are truncated to 255 chars  */
#define MC_MAXHITS     25     /* rows=25 in the search URL           */
#define MC_IDMAX       160    /* archive ids <= 100; real NASA ids reach 123+ (F5) */
#define MC_TITLEMAX    96
#define MC_MAXCAND     8
#define MC_NAMEMAX     200
#define MC_FMTMAX      24
#define MC_MAXSRV      6
#define MC_SRVMAX      64
#define MC_DIRMAX      160
#define MC_MAXATTEMPT  (1 + MC_MAXSRV)
#define MC_MAXFILES    64     /* (0.3) the item's video file list    */
#define MC_AUTHMAX     48     /* (0.7a) author / channel / uploader  */
#define MC_THUMBMAX    120    /* (1.0) McHit.thumb                   */

/* Largest picture we will hand to QuickTime. h264bsd itself has no
   hard cap (an SPS whose size does not fit its level only makes it
   size the DPB from num_ref_frames), but the codec's blitter is
   written around a 1280-pixel row (H264Codec.c), and a G3/G4 cannot
   decode more than that in real time anyway. */
#define MC_MAX_WIDTH   1280
#define MC_MAX_HEIGHT  1024

/* ---------------- a. search URL ---------------- */

/* Build the search URL for 'terms' (typed by the user, ASCII/MacRoman)
   and page number (1-based) into out[outMax]. Characters that would
   break the Lucene query, ( ) : [ ] { } ^ ~ " \ and every non-ASCII
   byte, become spaces; runs of spaces collapse. Returns 0 ok, -1 if
   the terms are empty after cleaning, -2 if out is too small. */
int mc_search_url(const char *terms, int page, char *out, long outMax);

/* (0.3) The query is built from the user's words like this:
     - every word is REQUIRED (joined with AND);
     - "a quoted phrase" stays one phrase;
     - plain words are lower-cased (so and/or/not are words, never
       Lucene operators); a word holding anything but letters and
       digits (c++, x-men, don't) is sent as a one-word phrase "..."
       -- archive.org's backend answers an error to backslash
       escapes, but takes any character inside quotes;
     - '"' and '\' and every non-ASCII byte separate words; a word
       with no letter or digit at all is dropped.
   scope MC_SCOPE_TITLE: title:(...) AND mediatype:movies
   scope MC_SCOPE_ANY:   (...) AND mediatype:movies   (every field)
   Both sorted by downloads: archive.org's advancedsearch has NO
   relevance order (without sort[] it returns index order, and
   sort[]=score is refused), so "title first, then everything" is our
   relevance. mc_search_url() = scope MC_SCOPE_TITLE.
   Returns 0 ok, -1 nothing to search for, -2 out too small. */
#define MC_SCOPE_TITLE 0
#define MC_SCOPE_ANY   1
int mc_search_url2(const char *terms, int scope, int page, char *out,
                   long outMax);
/* Only the q= part, unescaped (for the log and the tests). Same codes. */
int mc_search_query(const char *terms, int scope, char *out, long outMax);
/* (b19) bases: defaults "https://archive.org" / "http://archive.org" */
extern const char *mc_api_base;
extern const char *mc_dl_base;
/* <api_base>/metadata/<escaped id>. 0 ok, -1 too long / bad. */
int mc_meta_url(const char *id, char *out, long outMax);

/* Percent-encode s for a URL query (space -> '+'). 0 ok, -1 too long. */
int mc_query_escape(const char *s, char *out, long outMax);

/* Percent-encode s for a URL path ('/' kept, space -> %20).
   0 ok, -1 too long. */
int mc_path_escape(const char *s, char *out, long outMax);

/* ---------------- b. push JSON scanner ---------------- */

/* event kinds passed to the callback */
#define MC_J_STR       1     /* val/len = the (decoded) string      */
#define MC_J_NUM       2     /* val/len = the number's text         */
#define MC_J_LIT       3     /* val = "true" / "false" / "null"     */
#define MC_J_OBJ_BEGIN 4
#define MC_J_OBJ_END   5
#define MC_J_ARR_BEGIN 6
#define MC_J_ARR_END   7

struct McJson;
typedef void (*McJsonEvent)(void *user, const struct McJson *j, int kind,
                            const char *val, long len);

typedef struct McJson
{
    /* --- public, read-only inside the callback --- */
    int  depth;                              /* open containers */
    char kind[MC_JSON_DEPTH];                /* 'o' or 'a' per level */
    char key[MC_JSON_DEPTH][MC_JSON_KEYMAX]; /* current key per 'o' */
    long index[MC_JSON_DEPTH];               /* element # per 'a' */
    int  truncated;                          /* last string was cut */
    /* --- private --- */
    int  state, after, isKey, hexN, utfNeed;
    unsigned long hexV, utfCode, hiSurrogate;
    long slen;
    char str[MC_JSON_STRMAX];
    /* (F5) opt-in: wantRaw=1 -> raw[] = the string value UNFOLDED (UTF-8 kept,
       \u escapes re-encoded); read in the callback. The NASA provider needs
       the exact nasa_id bytes for /asset/ (str[] folds an en-dash to '-') */
    int  wantRaw;
    long rlen;
    char raw[MC_JSON_STRMAX];
    long bytes;
    int  err;
    McJsonEvent cb;
    void *user;
    /* --- (0.7c) opt-in extras; mc_json_init leaves them 0 = off ---
       lsink: if set, every string VALUE (not keys) is also copied here
       in full, up to lsinkMax-1 chars + NUL; at its MC_J_STR event
       lsinkLen = its length, or lsinkMax if it did not fit. Read it in
       the callback (j->str / val stay cut at 255 as always).
       deepSkip: 1 = a container that would nest deeper than
       its depth limit is skipped silently (no events) instead of being
       a syntax error (YouTube answers nest 39 deep). */
    char *lsink;
    long  lsinkMax, lsinkLen;
    int   deepSkip;
    int   deepMax;             /* 0 = MC_JSON_DEPTH_STD; at most
                                  MC_JSON_DEPTH                       */
    long  skipN;               /* private: open brackets being skipped */
    int   skipQ;               /* private: 1 in a string, 2 after \  */
} McJson;

/* Scalar events: depth = containers enclosing the value; if
   kind[depth-1]=='o' the value's key is key[depth-1], if 'a' its
   position is index[depth-1]. BEGIN events come after the push (so
   depth counts the new container), END events before the pop. */

void mc_json_init(McJson *j, McJsonEvent cb, void *user);
/* 0 ok so far, -1 syntax error (sticky: later calls also return -1) */
int  mc_json_feed(McJson *j, const char *buf, long n);
/* 0 if exactly one complete top-level value was seen, -1 otherwise */
int  mc_json_finish(McJson *j);

/* Non-ASCII text (\uXXXX escapes and raw UTF-8) is folded to plain
   ASCII: accented Latin-1 letters lose their accent, a few
   punctuation marks become their ASCII look-alikes, everything else
   becomes '?'. Plain ASCII is MacRoman-safe. */

/* ---------------- search results ---------------- */

typedef struct
{
    char identifier[MC_IDMAX];  /* provider's own id (IA identifier,
                                   YouTube video id, PeerTube uuid ...) */
    char title[MC_TITLEMAX];
    /* (0.7a) provider-independent extras; archive.org leaves them
       empty (author "" and dur_s 0 = not known) */
    char author[MC_AUTHMAX];
    long dur_s;
    /* (1.0) NOT grown: a bigger McHit (+120 B x 25) broke mc05 e2e K4
       (a memory budget somewhere in the streaming path); the PeerTube
       thumbnail lives beside it (mcpt_thumb in mc_provider.h) */
} McHit;

typedef struct
{
    McHit hits[MC_MAXHITS];
    int   count;
    long  numFound;        /* -1 if absent */
    int   more;            /* (0.7a) 1 = the provider says another page
                              exists, 0 = no, -1 = unknown (archive.org:
                              numFound decides) */
    int   prov;            /* (0.7a) MCP_ID_* of the provider that
                              filled it (set by mcf_search) */
    int   cur;             /* private */
    int   titleSeen;       /* private */
    McHit tmp;             /* private */
    McJson j;
} McSearch;

void mc_search_begin(McSearch *s);
int  mc_search_feed(McSearch *s, const char *buf, long n); /* 0 / -1 */
int  mc_search_end(McSearch *s);   /* hit count, or -1 bad/truncated */

/* ---------------- c. item metadata ---------------- */

/* format ranks, best first */
#define MC_RANK_512KB  1      /* "512Kb MPEG4": IA's Baseline 320x240 */
#define MC_RANK_MPEG4  2      /* "MPEG4": often the uploader's own    */
#define MC_RANK_H264   3      /* "h.264", "h.264 HD", ...             */
#define MC_RANK_H264IA 4      /* "h.264 IA": High profile, last       */

typedef struct
{
    char name[MC_NAMEMAX];
    char format[MC_FMTMAX];
    unsigned long size;      /* bytes, clamped to 0xFFFFFFFF */
    int  width, height;      /* 0 if not stated */
    int  rank;
    long uoff;               /* (0.7a) = McFile.uoff (0 = none)       */
    long dur_s;              /* (1.0) IA "length", 0 = not stated     */
} McCand;

/* (0.3) one row of an item's video file list */
#define MC_HINT_NEWER  0      /* "needs newer decoder?" (a guess)     */
#define MC_HINT_PLAYS  1      /* "plays now" (a guess): h.264, 512Kb  */
#define MC_STATE_HINT  0      /* not checked yet: show the hint       */
#define MC_STATE_PLAYS 1      /* moov checked: Baseline (or QT's own) */
#define MC_STATE_NEWER (-1)   /* moov checked: Main/High/CABAC/other  */

typedef struct
{
    char name[MC_NAMEMAX];
    char title[MC_TITLEMAX];  /* the file's own "title", may be ""  */
    char format[MC_FMTMAX];
    unsigned long size;       /* bytes, clamped to 0xFFFFFFFF; 0 = ? */
    int  width, height;
    int  hint;                /* MC_HINT_*                           */
    int  state;               /* MC_STATE_*                          */
    int  note;                /* (0.6) MC_FILE_NOTE_*: the verdict's
                                 per-file note (the list shows "may
                                 stutter" with an orange dot)          */
    unsigned long key;        /* (0.6.1) mc_film_key: same film = same
                                 key (IA "original" stem, else own stem) */
    unsigned long skey;       /* (0.6.1) hash of the file's own stem    */
    /* (0.7a) provider-independent extras (archive.org: all 0 / "").
       Kept small: McMeta holds 64 of these (mc_test: < 32000 bytes) */
    long uoff;                /* 1-based offset of the direct media URL
                                 in McMeta.upool; 0 = the provider builds
                                 it (archive.org: /download/ + servers)  */
    unsigned short kbps;      /* bitrate in kbit/s if stated, else 0    */
    short itag;               /* YouTube itag (18 = 360p MP4), else 0   */
    char codec[5];            /* "avc1", "mp4v" ... if the source says;
                                 "" = unknown (the moov decides)        */
    unsigned char resolve;    /* 1 = the provider needs one more request
                                 (McProvider.resolve_req) for the URL   */
    long dur_s;               /* (1.0) IA "length" (s); 0 = not known  */
} McFile;
#define MC_FILE_NOTE_NONE    0
#define MC_FILE_NOTE_STUTTER 1  /* Main/High larger than 640x480, or
                                   (0.6.1) G3: near its decode budget  */
#define MC_FILE_NOTE_HEAVY   2  /* (0.6.1) G3: well over its budget:
                                   the list says "too heavy (G3)"      */

typedef struct
{
    McCand cand[MC_MAXCAND];   /* sorted: rank, then file order */
    int    ncand;
    int    droppedCand;        /* candidates that did not fit / too long */
    char   server[MC_MAXSRV][MC_SRVMAX];
    int    nsrv;
    char   dir[MC_DIRMAX];
    char   title[MC_TITLEMAX];
    /* (0.3) every .mp4/.m4v/.mov file, natural name order (1x2 < 1x10) */
    McFile files[MC_MAXFILES];
    int    nfiles;
    int    droppedFiles;       /* did not fit / name too long */
    int    isDark;             /* item withdrawn */
    int    topKeys;            /* top-level keys seen (0 = "{}") */
    /* (0.7a) provider-independent extras */
    int    prov;               /* MCP_ID_* (set by mcf_meta)           */
    char   author[MC_AUTHMAX];
    long   dur_s;
    char  *upool;              /* direct URLs, NUL-separated (mcp_pool_add):
                                  a caller-owned buffer, NOT inside McMeta
                                  (mcf_meta attaches its static one; NULL =
                                  none: files needing a URL are dropped) */
    long   upoolMax, upoolLen;
    /* private */
    McCand tmp;
    char   tmpTitle[MC_TITLEMAX];
    unsigned long tmpOrig;     /* (0.6.1) key of the file's "original" */
    int    tmpBad;
    int    titleSeen;
    McJson j;
} McMeta;

void mc_meta_begin(McMeta *m);
int  mc_meta_feed(McMeta *m, const char *buf, long n);   /* 0 / -1 */
/* 0 ok, -1 bad/truncated JSON, -2 empty "{}" (no such item),
   -3 item is dark. Zero candidates is NOT an error: check ncand. */
int  mc_meta_end(McMeta *m);

/* (0.3) helpers for the file list */
/* strcmp, but case-blind and digit runs compared as numbers */
int  mc_natcmp(const char *a, const char *b);
/* "plays now" hint for a format label: MC_HINT_PLAYS / MC_HINT_NEWER.
   (0.4) level 1 also guesses "plays now" for "h.264 IA". */
int  mc_format_hint(const char *format);
/* readable name: the file's title, else the name without folders and
   without its extension */
void mc_file_label(const McFile *f, char *out, long outMax);
/* "plays now?" / "needs newer decoder?" / "PLAYS NOW" / "needs newer
   decoder" -- the mark shown in the list. (0.4) With the Main/High
   decoder (level 1) the two "no" marks read "may not play?" (a guess)
   and "will not play" (moov checked): a newer decoder is no longer the
   reason. Tokens: hint:may-not-play, fact:will-not-play. */
const char *mc_file_mark(const McFile *f);
/* grep-able token: hint:plays-now, hint:needs-newer-decoder,
   fact:plays-now, fact:needs-newer-decoder */
const char *mc_file_token(const McFile *f);
/* size as "376.4" (MB, one decimal) */
void mc_file_mb(const McFile *f, char *out);
/* the list row: "1x01 - The Cage   [h.264, 376.4 MB]  plays now?" */
void mc_file_row(const McFile *f, char *out, long outMax);
/* a McCand for the play code (rank from the format) */
void mc_file_cand(const McFile *f, McCand *c);

/* ---------------- (0.3) the test hook file ---------------- */
/* "Media Center Query": line 1 = search words; later lines may hold
   keywords (case-blind): download, insecure, confirm, list, file N. */
typedef struct
{
    char query[256];
    int  download;     /* tick "Download first"                    */
    int  insecure;     /* tick "Skip certificate checks (unsafe)"  */
    int  confirm;      /* allow a big download without asking      */
    int  list;         /* open hit 1, log its files, play nothing  */
    int  file;         /* 1-based file of hit 1 to play; 0 = none  */
    /* (0.5s) streaming hook runs: "serve N" = keep serving N s, then
       quit (closing the movie first); "stop N" = press Stop N s after
       the hand-off. 0 = not given */
    long serve;
    long stop;
    /* (0.7a) "source NAME": the provider (McProvider.key) to search
       with; "" = the current one */
    char source[16];
    /* (0.7d) "collection ID": the sub-source (McSubSource key) of the
       provider; "" = the current one. Implies "source collections" when
       no source line is given */
    char sub[64];
    /* (0.7) "stay": search, show the results in the window, play
       nothing, quit only on a Quit Apple event (screenshots) */
    int  stay;
    /* (F11) "select N": with "stay", select result row N (1-based) as a click would: details + poster */
    int  select;
} McHook;
/* text = the whole file (CR, LF or CRLF lines). 1 = there is a query
   (0.7: or a "collection ID" / a "query" line with no words: browse;
   or "stay": the window with that source, nothing searched).
   (0.7) "query WORDS" on any line sets the words; then line 1 is a
   keyword line too. Without a query line, line 1 is the words unless it
   is exactly "stay", or exactly two words "source NAME" / "collection
   ID" (so "source X" is valid on any line; to search the words "source
   code" write "query source code"). */
int  mc_hook_parse(const char *text, McHook *h);

/* ---------------- d. URL attempts ---------------- */

/* Fill urls[0..] (each MC_URLMAX) for file c of item id:
     http://archive.org/download/<id>/<file>
     http://<server><dir>/<file>    for each server, *.us.* first.
   Returns the number of URLs (>=1), or -1 if even the first would
   not fit. */
int mc_attempt_urls(const char *id, const McMeta *m, const McCand *c,
                    char urls[][MC_URLMAX], int maxUrls);

/* ---------------- e. what is in the moov ---------------- */

typedef struct
{
    char codec[5];        /* sample entry type: "avc1", "mp4v", ... */
    int  profile;         /* profile_idc, -1 if no avcC */
    int  compat;          /* constraint_set flags byte */
    int  level;           /* level_idc */
    int  width, height;   /* from the visual sample entry */
    /* (0.4) from the first SPS in avcC; defaults when sps == 0 */
    int  sps;             /* 1 = that SPS was read up to frame_mbs_only */
    int  chroma;          /* chroma_format_idc: 0 mono, 1 4:2:0, 2, 3   */
    int  depth_luma;      /* bit depth, 8 = normal                     */
    int  depth_chroma;
    int  frame_mbs_only;  /* 0 = interlaced coding (fields / MBAFF)    */
    /* (0.6.1 G3) from the VIDEO trak (hdlr 'vide'): mdhd + stts + ctts */
    long fps100;          /* frames per second x 100; 0 = unknown      */
    unsigned long dur_ms; /* video track duration in ms; 0 = unknown   */
    int  bframes;         /* 1 = a ctts box: frames reordered (B-frames) */
} McAvcInfo;

/* moov = the whole 'moov' box, header included (as FetchMoov gives).
   Finds the first video sample entry in any trak's stsd.
   Returns 0 found, -1 no video sample entry, -2 malformed. */
int mc_avc_profile(const unsigned char *moov, long len, McAvcInfo *info);

#define MC_PLAY_OK          0   /* Baseline H.264 within size limits  */
#define MC_PLAY_NATIVE      1   /* mp4v etc.: QuickTime 6 plays it    */
#define MC_PLAY_NOT_BASE   -1   /* Main/High/...: refuse              */
#define MC_PLAY_TOO_BIG    -2
#define MC_PLAY_NO_VIDEO   -3
#define MC_PLAY_UNKNOWN    -4   /* hev1, vp09, avc1 without avcC ...  */
#define MC_PLAY_UNTESTED    2   /* (0.4) Main/High INTERLACED: handed to
                                   QuickTime, but flagged "untested"   */

/* (0.4) What the installed decoder can play, found once at start-up
   by the app (MediaCenter.c DecoderLevel: H264 Decoder >= 0x00010011
   AND AVCDecLib present) and set here. Default 0, so every program
   that never calls the setter (H264 Stream, the 0.3 tests) behaves
   exactly as 0.3. It decides: the verdict below, the list hints and
   marks, and whether BuildReferenceMovie runs the B-frame rewrite. */
#define MC_DECODER_BASELINE  0  /* h264bsd decoder: Baseline only      */
#define MC_DECODER_MAINHIGH  1  /* decoder 17 + AVCDecLib: Main/High   */
void mc_set_decoder_level(int level);
int  mc_decoder_level(void);
/* (0.9.1) set by BuildReferenceMovie (H264Stream.c): 1 = the film has
   B-frames and their tables could NOT be retimed (it would play in the
   wrong order); cleared by every rebuild */
extern int mc_reorder_failed;

/* Verdict plus a one-line plain-English reason in msg[msgMax], for the
   decoder level set above. */
int mc_avc_verdict(const McAvcInfo *info, int found, char *msg, long msgMax);
/* (0.6) 1 = the last mc_avc_verdict(_at) said "Large for this Mac: it
   may stutter" (Main/High above 640x480): mc_fetch.c keeps it per file
   in McFile.note (MC_FILE_NOTE_STUTTER) */
int mc_avc_last_stutter(void);
/* (0.6.1) MC_FILE_NOTE_* of the last verdict (STUTTER or HEAVY) */
int mc_avc_last_note(void);

/* ==================================================================
   (0.6.1) G3 POLICY. Decoder 17d = FFmpeg 0.8 (AVCDecLib), scalar on a
   G3, AltiVec on a G4. A G3 is judged by decode WORK, in 16x16
   macroblocks per second:  MBs/s = ceil(w/16) * ceil(h/16) * fps
   (fps unknown -> MC_G3_FPS_UNKNOWN = 30, said in the verdict text).
   Budget = MHz * MC_G3_MBS_PER_MHZ_{BASE,MAIN}; B-frames cost
   MC_G3_BFRAME_PCT % of that work.
     need <= budget * MC_G3_PLAYS_PCT / 100    plays
     need <= budget * MC_G3_STUTTER_PCT / 100  may stutter
     more                                      too heavy for this G3
   Data behind the values (BUILD_NOTES_061.md "G3 policy" says which
   Pismo measurement retunes which constant):
   - Pismo 500 MHz, h264bsd v13, 320x240 Baseline: 29.4 fps Thousands,
     21.6 fps Millions (paint 3.4 ms vs 24 ms per frame).
   - Stage-3 FFmpeg-scalar estimates, Pismo 500: 480x360 Main 38-53
     ms/frame (690 MB -> ~15,200 MB/s = 30/MHz), 640x480 Baseline
     50-70 ms (1200 MB -> ~20,000 MB/s = 40/MHz), 640x480 Main 70-100+.
   - Mac mini G4 1.25 GHz (AltiVec): 640x480 High+B 15.6 ms/frame.
   A G4 or an unknown CPU keeps the 0.4b size rule only.
   ================================================================== */
/* (1.0) G3 RETUNE, PROVISIONAL: the real-G3 1.0 run is the release gate.
   The verdict now predicts the PAINTED frame rate on this G3 and
   compares it with the film's own rate:
     decode ms/frame = MBs/frame * (B ? BFRAME_PCT/100 : 1)
                       / (MHz * MBS_PER_MHZ_{BASE,MAIN}) * 1000   (CPU: scales with MHz)
     paint  ms/frame = w * h * bytes/px (Thousands 2, Millions 4)
                       / MC_G3_PAINT_BYTES_PER_MS                  (VRAM-write bound: no MHz)
     painted fps     = 1000 / (decode + paint), at most the film's fps
   (one CPU does both in turn, so the two limits add; the result is
   always <= min(decode-limited fps, paint-limited fps)).
     >= MC_G3_PLAYS_PCT % of the film's fps          plays now
     >= MC_G3_STUTTER_PCT % or >= MC_G3_STUTTER_FPS   may stutter
     less                                             too heavy
   Fitted to Pismo 500 MHz, Thousands, decoder 17f RGB16 (session 28D/28E):
   640x480 Baseline painted 12.2 fps -> 1000/12.2 - 12.7 ms paint = 69 ms
   decode = 1200 MB / (500 * 34.6) -> BASE 35; 640x480 Main/High with B
   9.1-9.6 fps -> 94 ms / 1.10 -> MAIN 28; paint 640x480x2 B in 12.7 ms
   = ~48,000 bytes/ms. Old values (0.6.1-0.8): BASE 40, MAIN 30, B 110 %,
   plays <= 75 % / stutter <= 125 % of an MB/s budget. */
#define MC_G3_MBS_PER_MHZ_BASE  35L   /* Baseline: MB/s per MHz (whole frame cost) */
#define MC_G3_MBS_PER_MHZ_MAIN  28L   /* Main/High (CABAC)                   */
#define MC_G3_BFRAME_PCT       110L   /* B-frames: decode x 1.10             */
#define MC_G3_PAINT_BYTES_PER_MS 48000L /* Pismo VRAM write, bytes per ms     */
#define MC_G3_PLAYS_PCT         85L   /* painted >= 85 % of the film's fps   */
#define MC_G3_STUTTER_PCT       50L   /* painted >= 50 % ...                 */
#define MC_G3_STUTTER_FPS       12L   /* ... or >= 12 fps: may stutter       */
#define MC_G3_FPS_UNKNOWN       30L   /* no usable mdhd/stts: assume 30 fps  */
#define MC_G3_MHZ_UNKNOWN      400L   /* Gestalt gave no clock: slow Pismo   */
#define MC_G3_MPEG4_W          320    /* a "512Kb MPEG4" without width/height */
#define MC_G3_MPEG4_H          240
/* stream vs download: MCS_STREAM_MARGIN_PCT, MCS_NET_MIN_* in
   mc_stream.h (mcs_net_download), part of the same policy */

#define MC_G3_PLAYS    0
#define MC_G3_STUTTER  1
#define MC_G3_HEAVY    2
#define MC_PCLASS_BASE 0              /* Baseline (CAVLC, no B)              */
#define MC_PCLASS_MAIN 1              /* Main/High                           */

/* the CPU, set once by the app (MediaCenter.c CpuFacts; host: MC_CPU_G3,
   MC_CPU_MHZ). Default: not a G3 -> every rule as in 0.6 */
void mc_set_cpu(int g3, long mhz);
/* (0.8) SMOOTH-FIRST rendition order. Set by the app: on when the CPU is
   a G3 or this is the G3 build, and the "smooth first" pref is on (mc_opts.h
   mo_smooth_active). Default 0 = every order exactly as in 0.7b. Read
   by the providers' order code (IA: mc_meta_smooth_order below, NASA, PeerTube,
   YouTube). */
void mc_set_smooth(int on);
int  mc_smooth(void);
/* (0.8) re-sort m->cand for smooth-first: "512Kb MPEG4" first, then the
   H.264 files smallest picture first (unknown size last), then plain
   "MPEG4", then High-profile "h.264 IA" last. Stable. Only the order of
   m->cand changes. */
void mc_meta_smooth_order(McMeta *m);
int  mc_cpu_g3(void);
long mc_cpu_mhz(void);                 /* MC_G3_MHZ_UNKNOWN if 0 on a G3 */
/* MBs/s x 100 for w x h at fps100 (0 -> MC_G3_FPS_UNKNOWN) */
unsigned long mc_mbs100(int w, int h, long fps100);
/* MC_G3_*; pct (may be NULL) = (1.0) the predicted painted fps as % of
   the film's fps (100 = keeps up). mc_g3_painted10 = painted fps x 10 */
long mc_g3_painted10(long mhz, int w, int h, long fps100, int pclass, int bframes);
/* (1.0) screen depth the G3 verdict assumes (16 = Thousands, 32 =
   Millions); default 16 (the G3 build switches to Thousands to play) */
void mc_set_screen_depth(int bits);
int  mc_screen_depth(void);
int  mc_g3_verdict(long mhz, int w, int h, long fps100, int pclass,
                   int bframes, long *pct);
/* (0.6.1) a lighter rendition of file fi of the same film for a G3:
   the largest sibling H.264 whose metadata size plays at 30 fps Main,
   else a "512Kb MPEG4" sibling; -1 = none. Siblings share mc_film_key */
int  mc_g3_lighter(const McMeta *m, int fi, long mhz);

/* (0.4) the same for an explicit level (tests) */
int mc_avc_verdict_at(const McAvcInfo *info, int found, int level,
                      char *msg, long msgMax);

/* ---------------- (1.0) durations and the details panel ---------------- */
/* "3820", "3820.5", "63:40", "1:02:03", "00:04:55.12", "0:04:55 (approx)",
   "64.06 s" -> seconds; -1 = not a duration */
long mc_dur_parse(const char *s);
/* "m:ss" or "h:mm:ss"; s <= 0 -> "" (the list then shows an en dash) */
void mc_dur_fmt(long s, char *out);
/* (F10 R10#16) like mc_dur_fmt, but "\320" (MacRoman en dash) while unknown (s <= 0) */
void mc_dur_or_dash(long s, char *out);
/* NASA metadata.json: the first of "QuickTime:Duration",
   "Composite:Duration", "Video:Duration" that parses; -1 = none */
long mc_dur_nasa_meta(const char *json);
/* the panel's mark line: "plays now on this G3" (cpu_g3 = the CPU the
   app runs on, from Gestalt; the build's CPU when unknown) */
#define MC_MARK_NOW       0
#define MC_MARK_NOW_GUESS 1
#define MC_MARK_STUTTER   2
#define MC_MARK_HEAVY     3
#define MC_MARK_NO        4
const char *mc_mark_word(int mark);
void mc_mark_line(int mark, int cpu_g3, char *out, long max);
/* "1965 \341 63:40 \341 640x480": parts that are 0 are left out */
void mc_meta_line1(int year, long dur_s, int w, int h, char *out, long max);
/* "H.264 High \341 376 MB" from profile_idc (0 = codec only) and bytes */
void mc_meta_line2(const char *codec, int profile, unsigned long bytes, char *out, long max);

#endif
