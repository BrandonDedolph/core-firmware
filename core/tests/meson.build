# Test harness: codec known-answer tests.
#
# Builds codec_kat as a host executable; the fixture directory is
# passed at runtime. `meson test` picks them up.

if target == 'sim'
  # libm needed only on platforms where it's a separate library;
  # macOS and most BSDs link math via libSystem and reject -lm.
  cc = meson.get_compiler('c')
  m_dep = cc.find_library('m', required: false)

  # TEST BUILD OPTIONS — deliberately NOT the firmware's.
  #
  # The project defaults are tuned for the thing that ships on a 32 MB
  # ARM7TDMI: -Os with LTO. Those are the wrong defaults for a test binary.
  # -Os inlines and reorders until a crash's stack trace names the wrong
  # function, and LTO can optimize away exactly the undefined behaviour a
  # sanitizer build exists to catch (a dead store past the end of an array
  # simply disappears). Tests want to be readable under a debugger and honest
  # under ASan/UBSan, and they are never size-constrained.
  #
  # -O1 rather than -O0: still fully debuggable, but keeps the codec KATs and
  # the 60-pick shuffle loops fast enough that nobody is tempted to skip the
  # suite. Applied per-target via override_options so the vendored codec
  # libraries the tests link against keep the firmware's own settings.
  test_opts = ['optimization=1', 'b_lto=false']

  codec_kat = executable(
    'codec_kat',
    sources: ['codec_kat.c'],
    dependencies: [codecs_dep, m_dep],
    override_options: test_opts,
  )

  vectors_dir = meson.current_source_dir() / 'codec-vectors'
  # codec_kat runs every vendored codec's KAT in one binary; one
  # meson test entry covers all of them. Failures print which codec
  # failed via the [codec] label in stderr.
  test('codec-kat', codec_kat,
       args: [vectors_dir],
       suite: 'unit')

  # flac-freestanding: the STREAMING FLAC decode path used on hw — open a
  # FLAC through flac_open_stream (a decoder_source_t pull source) with the
  # static arena instead of libc malloc, decode every frame, bit-compare to
  # the reference PCM, and assert the arena never OOM'd. Same flac.c + arena.c
  # the ARM build compiles; only the byte source differs (memory vs disk).
  flac_fs_test = executable(
    'flac_freestanding_test',
    sources: ['codecs/flac_freestanding_test.c', '../codecs/arena.c'],
    dependencies: [flac_dep],
    include_directories: include_directories('../codecs', '../codecs/dr_flac'),
    override_options: test_opts,
  )
  test('flac-freestanding', flac_fs_test, args: [vectors_dir], suite: 'unit')

  # flac-rg-chain: the post-decoder chain END TO END, with ReplayGain in it.
  # Every other codec suite decodes an untagged fixture and stops at the
  # decoder, so neither the ReplayGain pre-scale (the only arithmetic that
  # touches a sample after the decoder — and, uncapped, hard clipping on the
  # library's 34 positive-gain tracks until 2026-09-24) nor the ring ->
  # ISR-pull -> DMA-word path behind it had a check. This one splices
  # REPLAYGAIN_* tags into the sine fixture in RAM, runs the SAME
  # flac_meta.c / flac.c / arena.c / pcm_ring.c the device links, in the
  # device's step and pull sizes, packs the DMA words, and measures against
  # the reference: bit-exact untagged, level and waveform (>= 80 dB SNR, no
  # sample more than 1 LSB off) when tagged, and a positive gain capped at
  # the tagged peak's headroom — the case the old code fails, at ~20 dB.
  flac_rg_chain_test = executable(
    'flac_rg_chain_test',
    sources: ['codecs/flac_rg_chain_test.c', '../codecs/arena.c',
              '../codecs/flac_meta.c', '../codecs/meta_text.c',
              '../kernel/pcm_ring.c'],
    dependencies: [flac_dep, m_dep],
    include_directories: include_directories('../codecs', '../codecs/dr_flac',
                                             '../kernel'),
    override_options: test_opts,
  )
  test('flac-rg-chain', flac_rg_chain_test, args: [vectors_dir], suite: 'unit')

  # flac-vectors: the FLACs a real library holds, not just the one 44.1/16
  # sine. 24-bit at 44.1 and 96 kHz, 48 kHz, mono, a SEEKTABLE, the library's
  # 4608-sample blocks with a short last block, a 330 KB PICTURE behind a
  # 70 KB LYRICS comment with ReplayGain after it, APPLICATION and zero-length
  # PADDING blocks. Each opens through flac_open_stream under player.c's
  # 128 KB arena and is checked against libFLAC's own STREAMINFO MD5 (16-bit
  # output exactly; 24-bit natively, then the dithered s16 within 1.5 LSB and
  # unbiased), seeks into the short last block and past the end, and is parsed
  # by flac_meta_read without READING the picture. Same flac.c, flac_meta.c
  # and arena.c the ARM build links. The vectors and the library survey that
  # chose them: codec-vectors/README.md.
  flac_vectors_test = executable(
    'flac_vectors_test',
    sources: ['codecs/flac_vectors_test.c', '../codecs/arena.c',
              '../codecs/flac_meta.c', '../codecs/meta_text.c'],
    dependencies: [flac_dep],
    include_directories: include_directories('../codecs', '../codecs/dr_flac'),
    override_options: test_opts,
  )
  test('flac-vectors', flac_vectors_test, args: [vectors_dir], suite: 'unit')

  # mp3-freestanding: the STREAMING MP3 decode path used on hw — mirror of
  # flac-freestanding. Open the MP3 through mp3_open_stream (a decoder_source_t
  # pull source) with the static arena instead of libc malloc, decode every
  # frame, bit-compare to the reference PCM (pvmp3's own captured output, the
  # KAT truth for a lossy codec), and assert the arena stayed inside the budget
  # player.c sizes for and never OOM'd. Same mp3.c + arena.c the ARM build
  # compiles; only the byte source differs (memory vs disk).
  mp3_fs_test = executable(
    'mp3_freestanding_test',
    sources: ['codecs/mp3_freestanding_test.c', '../codecs/arena.c'],
    dependencies: [mp3_dep],
    include_directories: include_directories('../codecs', '../codecs/pvmp3'),
    override_options: test_opts,
  )
  test('mp3-freestanding', mp3_fs_test, args: [vectors_dir], suite: 'unit')

  # mp3-vectors: the widened MP3 vectors through the same streaming open and
  # arena budget as mp3-freestanding. 320 kbps CBR, 48 kHz VBR (Xing TOC) and
  # the same stream with a Fraunhofer VBRI header, each pinned by an MD5 of our
  # own decode (*.mp3.ref.pcm.md5); the 128 kbps file behind an ID3v2.4 tag
  # with a footer and a 330 KB APIC, in front of an APEv2 + ID3v1 trailer, and
  # behind 1500 bytes of sync-salted junk, each decoding to the bare file's
  # audio sample for sample with the cover SEEKED over, not read; id3_meta_read
  # on all of them; and MPEG-2.5 / free-format encoder output refused at open
  # with a defined error and a reusable arena.
  mp3_vectors_test = executable(
    'mp3_vectors_test',
    sources: ['codecs/mp3_vectors_test.c', '../codecs/arena.c'],
    dependencies: [mp3_dep],
    include_directories: include_directories('../codecs', '../codecs/pvmp3'),
    override_options: test_opts,
  )
  test('mp3-vectors', mp3_vectors_test, args: [vectors_dir], suite: 'unit')

  # mp3-frame: the framing layer (codecs/pvmp3/mp3_frame.c) on its own — the
  # 4-byte header across every version/layer/bitrate/rate/padding combination,
  # the ID3v2 prefix in all three versions with footers and chained tags, the
  # ID3v1/APE tail, Xing vs Info vs VBRI with every flag combination, the LAME
  # delay/padding fields, the TOC interpolation and the CBR estimate, plus a
  # streaming scan over a synthetic file with a junk prefix (two-header
  # validation). Pure functions over bytes: no vectors, no decoder.
  mp3_frame_test = executable(
    'mp3_frame_test',
    sources: ['codecs/mp3_frame_test.c', '../codecs/pvmp3/mp3_frame.c'],
    include_directories: include_directories('../codecs', '../codecs/pvmp3'),
    override_options: test_opts,
  )
  test('mp3-frame', mp3_frame_test, suite: 'unit')

  # id3-meta: the ID3 reader (codecs/pvmp3/id3_meta.c) — the SAME source the
  # ARM build links into core.elf. Builds tags in RAM and asserts the text
  # frames land in flac_meta_t: v2.2/v2.3/v2.4 layouts, all four encodings
  # (including real UTF-16 to UTF-8 in both endiannesses, with and without a
  # BOM, and a surrogate pair), TCON's numeric forms against the ID3v1 genre
  # table, "7/12" track numbers, an extended header, an APIC skipped by size,
  # an unsynchronised tag, and sizes that run off the end.
  id3_meta_test = executable(
    'id3_meta_test',
    sources: ['codecs/id3_meta_test.c',
              '../codecs/pvmp3/id3_meta.c',
              '../codecs/pvmp3/mp3_frame.c',
              '../codecs/meta_text.c'],
    include_directories: include_directories('../codecs', '../codecs/pvmp3'),
    override_options: test_opts,
  )
  test('id3-meta', id3_meta_test, suite: 'unit')

  # mp3-accuracy: is the decode RIGHT? The KAT only pins it against itself, so
  # this one compares pvmp3 against ffmpeg's decoder on real music — 128 and
  # 320 kbps CBR, VBR with a Xing TOC at 44.1 and 48 kHz, the 48 kHz stream
  # behind a VBRI header, and an MPEG-2 mono file — to the ISO 11172-4 full-accuracy
  # bounds (PSNR >= 96 dB, peak error <= 2 LSB after alignment). The reference
  # PCM is stored as FLAC and decoded here with the tree's own dr_flac, which
  # is lossless and half the size. See codec-vectors/README.md for provenance.
  mp3_accuracy_test = executable(
    'mp3_accuracy_test',
    sources: ['codecs/mp3_accuracy_test.c'],
    dependencies: [mp3_dep, flac_dep, m_dep],
    include_directories: include_directories('../codecs', '../codecs/pvmp3',
                                             '../codecs/dr_flac'),
    override_options: test_opts,
  )
  test('mp3-accuracy', mp3_accuracy_test, args: [vectors_dir], suite: 'unit')

  # mp3-seek: seeking by the Xing TOC (44.1 kHz V5, 48 kHz V2) and, for the
  # VBRI copy of the 48 kHz file, proportionally by byte. Seeks each to a set of
  # targets, decodes a slice at each, and finds where that slice actually sits
  # in the reference by correlation — so the assertion is about the audio the
  # listener would hear, not about arithmetic agreeing with itself. Landing
  # error is held to one frame plus the TOC's 1 %-of-file granularity, and a
  # seek past the end must leave the decoder at a clean EOS.
  mp3_seek_test = executable(
    'mp3_seek_test',
    sources: ['codecs/mp3_seek_test.c'],
    dependencies: [mp3_dep, flac_dep, m_dep],
    include_directories: include_directories('../codecs', '../codecs/pvmp3',
                                             '../codecs/dr_flac'),
    override_options: test_opts,
  )
  test('mp3-seek', mp3_seek_test, args: [vectors_dir], suite: 'unit')

  # mp3-robust: the inputs a user's library actually contains. A truncated
  # tail, a bit flipped inside a frame, junk spliced between frames, a Layer II
  # file, an 8 kHz MPEG-2.5 file (refused: the DAC cannot clock it), an ID3 tag
  # claiming more bytes than the file holds, and a file that is not MPEG at
  # all. Every case must terminate with a defined answer and never read out of
  # bounds — run under the ASan/UBSan job like every other suite.
  mp3_robust_test = executable(
    'mp3_robust_test',
    sources: ['codecs/mp3_robust_test.c'],
    dependencies: [mp3_dep],
    include_directories: include_directories('../codecs', '../codecs/pvmp3'),
    override_options: test_opts,
  )
  test('mp3-robust', mp3_robust_test, args: [vectors_dir], suite: 'unit')

  # readahead: the block-buffering shim (codecs/readahead.c) that collapses a
  # decoder's many tiny reads into a few large backing reads — the fix for the
  # ~27 s on-device MP3 startup. Backed by an instrumented in-RAM source that
  # counts backing reads, so the test proves both byte-exactness and coalescing.
  # Same readahead.c the ARM build compiles.
  readahead_test = executable(
    'readahead_test',
    sources: ['codecs/readahead_test.c', '../codecs/readahead.c'],
    include_directories: include_directories('../codecs'),
    override_options: test_opts,
  )
  test('readahead', readahead_test, suite: 'unit')

  # flac-meta: the FLAC metadata reader (codecs/flac_meta.c) — the SAME source
  # the ARM build links into core.elf. Backs a decoder_source_t with an in-RAM
  # buffer and asserts: the committed KAT vector parses to sample_rate 44100 /
  # 1 s duration (its VORBIS_COMMENT has no tags), a synthetic FLAC we build in
  # RAM round-trips a full tag set (title/artist/ALBUMARTIST fallback/album/
  # genre/"7/12" track/"2021-05-01" date) with UTF-8 stripped, and malformed /
  # hostile inputs return -1 or bail without overrunning. Takes the fixture dir
  # as argv[1] to find the KAT flac.
  flac_meta_test = executable(
    'flac_meta_test',
    sources: ['codecs/flac_meta_test.c', '../codecs/flac_meta.c',
              '../codecs/meta_text.c'],
    include_directories: include_directories('../codecs'),
    override_options: test_opts,
  )
  test('flac-meta', flac_meta_test, args: [vectors_dir], suite: 'unit')

  # diskbuf: the MB-scale anti-skip buffer (codecs/diskbuf.c) that reads ahead in
  # bursts so the drive head parks between refills (the "constant arm movement"
  # fix). Backed by the same instrumented in-RAM source; asserts byte-exactness
  # across reads/seeks AND that the pump is bursty (fills to high, idles, refills
  # below low). Same diskbuf.c the ARM build compiles.
  diskbuf_test = executable(
    'diskbuf_test',
    sources: ['codecs/diskbuf_test.c', '../codecs/diskbuf.c'],
    include_directories: include_directories('../codecs'),
    override_options: test_opts,
  )
  test('diskbuf', diskbuf_test, suite: 'unit')

  # flac-seek-end: seeks across a FLAC through the player's real chain (dr_flac
  # over read-ahead over diskbuf). The seek search probes past the end of the
  # file; that must never latch diskbuf's disk error, which stops the queue.
  flac_seek_end_test = executable(
    'flac_seek_end_test',
    sources: ['codecs/flac_seek_end_test.c', '../codecs/arena.c',
              '../codecs/diskbuf.c', '../codecs/readahead.c'],
    dependencies: [flac_dep],
    include_directories: include_directories('../codecs', '../codecs/dr_flac'),
    override_options: test_opts,
  )
  test('flac-seek-end', flac_seek_end_test, args: [vectors_dir], suite: 'unit')

  # text: the freestanding antialiased text renderer (core/ui/text.c) — the
  # SAME source the ARM build links into core.elf. Renders "Ag" into a small
  # RGB565 buffer over a known bg/ink and asserts width is positive+additive
  # and matches the draw advance, that interior pixels blended toward the ink
  # (incl. partial-coverage greys, proving the gamma blend ran), that pixels
  # outside coverage are untouched, and that drawing off every edge writes no
  # OOB (sentinel guard cells bracket the framebuffer). No MMIO, plain cc.
  text_test = executable(
    'text_test',
    sources: ['ui/text_test.c', '../ui/text.c'],
    include_directories: include_directories('../ui'),
    override_options: test_opts,
  )
  test('text', text_test, suite: 'unit')

  # chrome: the shared list/panel chrome (core/ui/chrome.c) — the SAME source
  # the ARM build links into core.elf. This target is the reason chrome.c
  # exists: every function in it was a `static` inside kernel/main.c, which
  # meson builds only for target == 'hw', so none of the list geometry,
  # selection bars, scroll clamps or header layout could be checked without
  # flashing the device. Draws into console.c's back buffer and measures glyphs
  # through text.c; the marquee's clock is injected and left unset here, so
  # overflowing titles clip. Assertions read pixels back out of the
  # framebuffer rather than trusting return values.
  chrome_test = executable(
    'chrome_test',
    sources: ['ui/chrome_test.c', '../ui/chrome.c', '../ui/text.c',
              '../ui/palette.c', '../kernel/console.c'],
    include_directories: include_directories('../ui', '../kernel', '../hal'),
    override_options: test_opts,
  )
  test('chrome', chrome_test, suite: 'unit')

  # screen_battery: the low-battery warning UI (core/ui/screen_battery.c) — the
  # SAME source the ARM build links into core.elf. The renders are checked
  # against the framebuffer (full-panel coverage, red kept inside the glyph, the
  # toast touching nothing outside its plate and reporting exactly that plate as
  # damage), and the pure battwarn_* state machine is driven through the whole
  # flap-prevention sequence with the clock straddling the 32-bit timer wrap.
  # Pulls in screen_charging.c for the shared battery glyph + palette, and
  # hw/battery.h (header only, no MMIO) to static-assert the level contract.
  screen_battery_test = executable(
    'screen_battery_test',
    sources: ['ui/screen_battery_test.c', '../ui/screen_battery.c',
              '../ui/screen_charging.c', '../ui/chrome.c', '../ui/text.c',
              '../ui/palette.c', '../kernel/console.c'],
    include_directories: include_directories('../ui', '../kernel', '../hal'),
    override_options: test_opts,
  )
  test('screen_battery', screen_battery_test, suite: 'unit')

  # screen_charging: the charging screen's Hold treatment. The dark modals
  # have no chrome, so main.c paints no Hold banner there (banner_hosted) and
  # the corner padlock (screen_charging_lock_render) is all Hold shows. The
  # framebuffer proves the top band is bare field either way, that the glyph
  # lands in the design's corner box in the muted tone, and that it changes
  # nothing else on either sibling field.
  screen_charging_test = executable(
    'screen_charging_test',
    sources: ['ui/screen_charging_test.c', '../ui/screen_charging.c',
              '../ui/screen_battery.c', '../ui/chrome.c', '../ui/text.c',
              '../ui/palette.c', '../kernel/console.c'],
    include_directories: include_directories('../ui', '../kernel', '../hal'),
    override_options: test_opts,
  )
  test('screen_charging', screen_charging_test, suite: 'unit')

  # wheel: the wheel acceleration state machine and A-Z locator
  # (core/ui/wheel.c) — the SAME source the ARM build links into core.elf.
  # Its clock, row-initial source and click are injected, so every event here
  # is an exact (delta, gap) pair and the assertions are the exact selection
  # indices a spin lands on: the detent arithmetic (never 1,1,2), the flick
  # cap, the clamps, the velocity curve event by event (1,2,5,7,8), the
  # letter-mode latch surviving a slowdown AND a pause the plate outlives
  # (while the same pause with nothing latched is still a plain reset), the
  # letterless-screen fall-through, letter stepping at both ends, the letter-
  # step seam standing in for the run index, the plate's hold window to the
  # microsecond, and a gap across the 32-bit clock wrap.
  wheel_test = executable(
    'wheel_test',
    sources: ['ui/wheel_test.c', '../ui/wheel.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('wheel', wheel_test, suite: 'unit')

  # letterindex: the A-Z run index (core/ui/letterindex.c) — the SAME source
  # the ARM build links into core.elf. It is the piece that decides whether a
  # list gets an A-Z plate at all and where a letter detent lands, and both
  # judgements are invisible on the device: an index that wrongly said "this
  # list is not sorted" would look exactly like a feature nobody had built.
  # The per-row initial is injected, so each "list" here is a string of
  # letters — which is how the collation cases that actually bite (a '#' group
  # BEFORE A and a second one AFTER Z, rows in no order at all, an unsorted
  # list) each cost one literal. Sentinels bracket the index struct, and the
  # step cases are wheel_test §6's, because Stage B swaps the walk for this.
  letterindex_test = executable(
    'letterindex_test',
    sources: ['ui/letterindex_test.c', '../ui/letterindex.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('letterindex', letterindex_test, suite: 'unit')

  # search: Music > Search (core/ui/search.c) — the SAME source the ARM build
  # links into core.elf. It is the first screen here whose whole value is a
  # JUDGEMENT rather than a fact — which of two matches the person meant — and
  # none of that is visible from a screenshot: "Sunflower Bean" above "The
  # Sun", the one artist above two hundred songs, an accented album reachable
  # from an unaccented query, an apostrophe the 39-cell ring cannot type
  # crossed anyway, and the cap admitting how much it hid. The library is
  # injected, so the fixture is thirty names chosen for exactly those cases.
  # §6-8 are the painter in chrome_test.c's style — render into console_fb()
  # and read the pixels back — because the layout's claims (the status band is
  # untouched, the scrollbar column is untouched in PICK, the footer appears
  # only when something was hidden) are the ones a renderer breaks by accident.
  search_test = executable(
    'search_test',
    sources: ['ui/search_test.c', '../ui/search.c', '../ui/chrome.c',
              '../ui/text.c', '../ui/palette.c', '../library/fold.c',
              '../library/names.c', '../kernel/console.c'],
    include_directories: include_directories('../ui', '../kernel', '../hal', '.'),
    override_options: test_opts,
  )
  test('search', search_test, suite: 'unit')

  # keyhold: tap-vs-hold press-length arbitration (core/ui/keyhold.c) — the
  # SAME source the ARM build links into core.elf, driving PLAY (tap = pause,
  # hold = sleep), MENU (tap = back, hold = the main menu) and, through
  # ui/gesture.c, RIGHT/LEFT (tap = skip, hold = seek). Pure integer logic
  # over (is_down, clock) samples. Asserts that a press yields exactly ONE
  # action decided by its length: silent at the down-edge, TAP on release
  # under the threshold, HOLD on the first pass at it, a silent release after
  # a HOLD (the wake case), the swallowed-tap rule (a press that woke the
  # backlight taps nothing but can still hold), the VOID rule (a press that
  # dismissed a modal produces neither action), keyhold_held() through a
  # press, two instances with different thresholds not disturbing each other,
  # the mid-press reset, and a press across the 32-bit clock wrap.
  keyhold_test = executable(
    'keyhold_test',
    sources: ['ui/keyhold_test.c', '../ui/keyhold.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('keyhold', keyhold_test, suite: 'unit')

  # gesture: the press-length GESTURES (core/ui/gesture.c) — the SAME source
  # the ARM build links into core.elf. The RIGHT/LEFT skip-vs-seek machine
  # (its latched "allowed" rule, the aim, the ramp table to the microsecond,
  # the end-of-track clamps, the single commit on release, cancel and void)
  # and the PLAY-tap policy (which screens start a queue and which pause).
  # Every case is a sequence of (is_down, clock, allowed, elapsed, total)
  # samples fed the way the main loop feeds it, and the assertions are the
  # action and the exact aim target in seconds.
  gesture_test = executable(
    'gesture_test',
    sources: ['ui/gesture_test.c', '../ui/gesture.c', '../ui/keyhold.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('gesture', gesture_test, suite: 'unit')

  # sleeptimer: the sleep timer's countdown (core/ui/sleeptimer.c) — the SAME
  # source the ARM build links into core.elf. Pure integer arithmetic over
  # (clock) samples, and the reason it is a unit at all is the 1 MHz
  # USEC_TIMER's ~71.6-minute 32-bit wrap: a 120-minute countdown crosses it
  # TWICE, which nothing on the device can be asked to demonstrate. Asserts
  # the minute boundaries, that FIRE happens exactly once and disarms, the
  # full two-hour run across both wraps at 100 ms per feed, that coarse and
  # irregular feeds carry their remainder instead of drifting, re-arming, the
  # token's text and its bounds check, and that remaining is never 0 while
  # armed.
  sleeptimer_test = executable(
    'sleeptimer_test',
    sources: ['ui/sleeptimer_test.c', '../ui/sleeptimer.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('sleeptimer', sleeptimer_test, suite: 'unit')
  # jackwatch: the pause-on-unplug policy (core/ui/jackwatch.c) — the SAME
  # source the ARM build links into core.elf, fed one debounced jack level per
  # main-loop pass. It replaced five untested lines inline in kernel/main.c,
  # which is not host-built, so these are the first assertions this decision
  # has ever had: -1 ("the detect line is not trusted on this device") is not
  # a level and can neither prime nor pause; a boot with an empty jack is a
  # prime, not a pull-out; a pull while playing is exactly one PAUSE; a pull
  # while paused is only an OUT; re-inserting is only an IN, NEVER a resume; the wake re-prime
  # moves the believed level with no action; raw-edge bookkeeping counts
  # transitions but not the first reading; and the module does no timing of
  # its own (a pull across the 32-bit clock wrap still pauses).
  jackwatch_test = executable(
    'jackwatch_test',
    sources: ['ui/jackwatch_test.c', '../ui/jackwatch.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('jackwatch', jackwatch_test, suite: 'unit')

  # thumb: the freestanding nearest-neighbor RGB565 downscaler (core/ui/thumb.c)
  # — the SAME source the ARM build links into core.elf. Shrinks a loaded
  # folder.art to a list chip / album-detail cover when no folder.thm is present.
  # Asserts an exact identity copy (dst == src dims), a hand-worked 4x4->2x2 pixel
  # selection, in-bounds source reads + no OOB writes for a non-integer ratio
  # (120->22, sentinel-guarded dst), and the zero/negative-dim no-op. Plain cc.
  thumb_test = executable(
    'thumb_test',
    sources: ['ui/thumb_test.c', '../ui/thumb.c'],
    include_directories: include_directories('../ui'),
    override_options: test_opts,
  )
  test('thumb', thumb_test, suite: 'unit')

  # artcache: the album-cover cache (core/ui/artcache.c) — the SAME source the
  # ARM build links into core.elf — driven the way the album list drives it.
  # fat32_read_file is stubbed by the test (it is artcache.c's only FS entry
  # point), so every cache miss is a counted, ordered "disk read": the test
  # measures what a scroll gesture costs in reads and which covers load first,
  # which on the device are the reads issued synchronously under the wheel.
  artcache_test = executable(
    'artcache_test',
    sources: ['ui/artcache_test.c', '../ui/artcache.c', '../ui/thumb.c'],
    include_directories: include_directories('../ui', '../fs'),
    override_options: test_opts,
  )
  test('artcache', artcache_test, suite: 'unit')

  # settings: the Settings state model (core/ui/settings.c) — the SAME source the
  # ARM build links into core.elf. Pure model logic (no framebuffer/hardware), so
  # it compiles with plain cc. Asserts defaults, that activate() toggles Shuffle
  # and cycles Repeat OFF->ALL->ONE->OFF, that adjust() clamps Volume/Bass and
  # Display Brightness to range, that Backlight cycles its discrete list, and that
  # Root rows return the right ENTER_*/RESET action codes plus value/kind report,
  # and that Sleep Timer cycles Off/15/30/60/90/120 reporting the SLEEPTIMER
  # action — "changed, but runtime-only", the code that keeps arming it off the
  # user's disk. kernel/datetime.c is linked because Date & Time's first row
  # formats the injected clock through it.
  settings_test = executable(
    'settings_test',
    sources: ['ui/settings_test.c', '../ui/settings.c', '../ui/eq.c',
              '../kernel/datetime.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('settings', settings_test, suite: 'unit')

  # eq: the equaliser preset table (core/ui/eq.c) — the SAME source the ARM
  # build links into core.elf. Pure: names, five band gains and five centre
  # codes per preset. Asserts the gains against an independently typed fixture,
  # the structural limits hal_eq_set's register encoder relies on (+/-12 dB,
  # 2-bit centre codes, no bandwidth bit on either shelf), the pre-cut rule,
  # and who owns the shelves when a preset is on.
  eq_test = executable(
    'eq_test',
    sources: ['ui/eq_test.c', '../ui/eq.c'],
    include_directories: include_directories('../ui'),
    override_options: test_opts,
  )
  test('eq', eq_test, suite: 'unit')

  # settime: the Set Date & Time field editor's model (core/ui/settime.c) — the
  # SAME source the ARM build links into core.elf. A field editor is nothing
  # but edge cases and the only way to find them at the bench is to stand there
  # turning a wheel, so: 31 January stepped into February (and into a leap
  # February), the year clamping where every other field wraps, midnight and
  # noon both reading 12, an AM/PM plate that moves the hour by exactly twelve
  # without dragging the hour plate with it, and Select reporting "done"
  # exactly once, on the last plate, in both 12- and 24-hour mode.
  settime_test = executable(
    'settime_test',
    sources: ['ui/settime_test.c', '../ui/settime.c', '../kernel/datetime.c',
              '../ui/wheel.c'],
    include_directories: include_directories('../ui', '.'),
    override_options: test_opts,
  )
  test('settime', settime_test, suite: 'unit')

  # palette: the seven theme tables + theme_set() (core/ui/palette.c) — the SAME
  # source the ARM build links into core.elf. Asserts every table is fully
  # populated, that light themes are light and dark themes dark (the selection
  # bar is derived from ink/surface, so polarity is what keeps it legible), the
  # derived-tone contract documented in palette.h, and that theme_set() loads
  # exactly the named table with anything out of range landing on Linen.
  palette_test = executable(
    'palette_test',
    sources: ['ui/palette_test.c', '../ui/palette.c'],
    include_directories: include_directories('../ui'),
    override_options: test_opts,
  )
  test('palette', palette_test, suite: 'unit')

  # hw-mmio golden-trace tests: compile the freestanding hw drivers
  # host-side with -DMMIO_MOCK so the recording fake bus
  # (hw_mmio/mmio_mock.c) captures the exact register-access grammar,
  # then assert it. This is the only automated check of the BCM/LCD
  # transaction stream — clicky models no BCM, the device needs a logic
  # analyzer. The drivers compile unchanged (freestanding: stdint +
  # hal.h + the mmio.h seam only); in the firmware build the same seam
  # is a static-inline volatile deref, so core.bin is byte-identical.
  hw_mmio_inc = include_directories('../hal/hw', '../hal', 'hw_mmio')

  uart_trace_test = executable(
    'uart_trace_test',
    sources: ['hw_mmio/uart_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/uart.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-uart-trace', uart_trace_test, suite: 'unit')

  lcd_trace_test = executable(
    'lcd_trace_test',
    sources: ['hw_mmio/lcd_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/lcd.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-lcd-trace', lcd_trace_test, suite: 'unit')

  # hw-bcm-init: the BCM bootstrap + firmware upload (bcm_init/lcd_recover in
  # hal/hw/lcd.c) against the recording mock bus. This is a RECOVERY path that
  # nothing on the normal boot path calls, and it can never run on the device
  # without risking the only debug channel the device has — so this golden
  # trace, asserted step for step against docs/hw/02-lcd.md "Bootstrap and
  # firmware upload", is the only check it will ever get before hardware.
  # Built with -DLCD_RECOVER_ON_WAKE=1 so the post-wake wiring is exercised
  # too; the shipping image leaves that flag at its default of 0.
  bcm_init_test = executable(
    'bcm_init_test',
    sources: ['hw_mmio/bcm_init_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/lcd.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK', '-DLCD_RECOVER_ON_WAKE=1'],
    override_options: test_opts,
  )
  test('hw-bcm-init', bcm_init_test, suite: 'unit')

  # Static header<->doc consistency: pp5022.h addresses vs the
  # docs/hw/ reference + internal stride/window invariants. Pure source
  # parsing (no ARM build needed), so it runs in the common test path.
  # Catches the dropped-zero and byte-vs-word-stride bug classes. The
  # ELF-layout half (crt0/linker asserts, needs core.elf) runs via
  # `make verify-hw`.
  py = find_program('python3', required: false)
  if py.found()
    test('hw-doc-consistency', py,
         args: [meson.current_source_dir() / 'scripts' / 'check_hw_consistency.py'],
         suite: 'unit')
  endif

  # hw-sched: the cooperative scheduler's task-table + round-robin
  # policy, compiled host-side with -DSCHED_TEST against inert stubs for
  # the two asm symbols (switch_context / task_trampoline). Proves task
  # add/bounds, round-robin selection, done-task skipping, and the
  # single-runnable no-switch case. The context-switch asm itself is not
  # reachable from here — it is covered by the boot-smoke CI job, which boots
  # the linked image in clicky and requires `core: idle task entered`, a line
  # printed from inside a task reached only through switch_context and
  # task_trampoline (tests/clicky/boot_uart.golden).
  sched_test = executable(
    'sched_test',
    sources: ['hw_sched/sched_test.c',
              'hw_sched/sched_test_mocks.c',
              '../kernel/sched.c'],
    include_directories: include_directories('../kernel'),
    c_args: ['-DSCHED_TEST'],
    override_options: test_opts,
  )
  test('hw-sched', sched_test, suite: 'unit')

  # hw-timer: the interrupt dispatcher + 100 Hz timer tick, compiled
  # host-side with -DMMIO_MOCK against the recording fake bus. Asserts
  # timer_init's exact register grammar (arm CFG + unmask), that
  # timer_tick_isr acks by reading TIMER1_VAL and advances the counter,
  # that irq_dispatch only ticks when CPU_INT_STAT shows TIMER1 pending,
  # and the sleep_ms tick math (a sched_yield stub advances the mocked
  # tick so the cooperative wait terminates). The IRQ entry asm and real
  # interrupt delivery are not reachable host-side; they are covered by the
  # boot-smoke CI job, whose settle window requires the run to survive live
  # timer IRQs through our own vector table — a broken entry lands in the
  # fault vectors, which panic over the same UART and fail the check.
  timer_test = executable(
    'timer_test',
    sources: ['hw_timer/timer_test.c',
              'hw_timer/timer_test_stubs.c',
              '../kernel/timer.c',
              '../kernel/irq.c',
              'hw_mmio/mmio_mock.c'],
    include_directories: include_directories('../hal', '../hal/hw', '../kernel', 'hw_mmio'),
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-timer', timer_test, suite: 'unit')

  # hw-clock: the PLL/clock-boost driver's register grammar (arm CFG +
  # lock poll + timing), the bounded lock-spin (clicky never sets the PLL
  # lock bit), and the boost refcount edges — host-side under -DMMIO_MOCK.
  # clock.c now also orchestrates the suspend-time DEV_EN gating through
  # the owning drivers (uart/piezo/i2c), so they link in; none of them
  # emits bus traffic unless a gate function is called.
  clock_test = executable(
    'clock_test',
    sources: ['hw_clock/clock_test.c',
              '../kernel/clock.c',
              '../hal/hw/uart.c',
              '../hal/hw/piezo.c',
              '../hal/hw/i2c.c',
              'hw_mmio/mmio_mock.c'],
    include_directories: include_directories('../hal', '../hal/hw', '../kernel', 'hw_mmio'),
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-clock', clock_test, suite: 'unit')

  # hw-clock-gate: the suspend-time DEV_EN hygiene — clock_gate_suspend
  # clears exactly SER0/PWM/I2C (one masked RMW each, DEV_OPTO and the
  # ROM's bits untouched), resume restores only what was on, and each
  # driver re-gates itself on its next use so nothing can spin against an
  # unclocked block. The i2c/uart golden traces elsewhere never suspend
  # and are unchanged by this.
  gate_test = executable(
    'gate_test',
    sources: ['hw_clock/gate_test.c',
              '../kernel/clock.c',
              '../hal/hw/uart.c',
              '../hal/hw/piezo.c',
              '../hal/hw/i2c.c',
              'hw_mmio/mmio_mock.c'],
    include_directories: include_directories('../hal', '../hal/hw', '../kernel', 'hw_mmio'),
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-clock-gate', gate_test, suite: 'unit')

  # hw-audio: the first-sound driver chain (I2C controller -> WM8758
  # codec -> I2S serializer), host-side under -DMMIO_MOCK. The only
  # automated check of the audio register grammar — clicky models no
  # I2C/I2S/DAC and the device needs a logic analyzer; sound itself is
  # the on-device proof. Asserts i2c_init/i2c_send grammar + guards, the
  # 30-write wm8758_init as the datasheet power-up (75k VMID, the 100 ms
  # rise before the output unmute, POBCTRL off last, DAC left muted), the
  # draining wm8758_powerdown, the reset-free wm8758_retune, i2s_init
  # clock+FIFO grammar, and the polled write (TXFree poll + packed word,
  # plus the no-drain bail).
  audio_trace_test = executable(
    'audio_trace_test',
    sources: ['hw_audio/audio_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/i2c.c',
              '../hal/hw/wm8758.c',
              '../hal/hw/i2s.c',
              '../hal/hw/dma.c'],
              # No ata.c: the two ATA cases that were misfiled in this suite
              # moved to hw_ata. Linking a driver a test does not exercise
              # invites exactly that kind of drift back.
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-audio', audio_trace_test, suite: 'unit')

  # fat32: the read-only FAT32 reader, host-tested against a synthetic
  # image (BytesPerSector 2048 like the stock iPod 80 GB drive, plus a
  # file spanning two clusters) generated by make_fat32_image.py. Portable
  # logic, no MMIO — plain cc. Verifies mount, the 8.3 lookup (hit/miss,
  # case-insensitive), and full + partial file reads.
  if py.found()
    fat32_img = custom_target('fat32-test-image',
      output: 'fat32_test.img',
      command: [py, files('scripts' / 'make_fat32_image.py'), '@OUTPUT@'])
    fat32_test = executable('fat32_test',
      sources: ['fs/fat32_test.c', '../fs/fat32.c'],
      include_directories: include_directories('../fs'),
      override_options: test_opts)
    test('fat32', fat32_test, args: [fat32_img], suite: 'unit')
  endif

  # m3u: the M3U8 playlist reader. No image and no python needed — the parser
  # takes a byte-source callback precisely so a malformed playlist is a string
  # literal in the test rather than a synthetic FAT32 volume, and the corpus
  # here is mostly malformed on purpose (BOM, CRLF, backslashes, "..", control
  # bytes, over-long lines, more tracks than the caller's array, a source that
  # never ends). It links fat32.c as well because the last section drives the
  # on-disk adapter m3u_parse_file() against a hand-built in-RAM volume.
  #
  # The endless-source case would HANG rather than fail if the byte cap
  # regressed, so this test carries meson's default timeout deliberately.
  m3u_test = executable('m3u_test',
    sources: ['fs/m3u_test.c', '../fs/m3u.c', '../fs/fat32.c'],
    include_directories: include_directories('../fs'),
    override_options: test_opts)
  test('m3u', m3u_test, suite: 'unit')

  # pcm-ring: the SPSC PCM ring that decouples the streaming disk pump
  # (producer) from the DMA-completion ISR (consumer). Portable logic, no
  # MMIO — verifies free/fill accounting, over-write / under-read clamping,
  # the power-of-two wrap, and end-to-end FIFO byte integrity across many
  # wrap cycles.
  pcm_ring_test = executable(
    'pcm_ring_test',
    sources: ['kernel/pcm_ring_test.c', '../kernel/pcm_ring.c'],
    include_directories: include_directories('../kernel'),
    override_options: test_opts,
  )
  test('pcm-ring', pcm_ring_test, suite: 'unit')

  # config: settings persistence (kernel/config.c) — the ONLY code in the
  # firmware that writes to the user's disk, so this is the highest-stakes
  # test in the suite. Four layers over an in-RAM FAT32 volume with
  # BytesPerSector 2048 at a non-zero partition base (the geometry that makes
  # the right and wrong LBA formulas differ):
  #   1. fat32_file_lba pins the absolute LBA to
  #      part_lba + cluster_fs_sector * sec_ratio, and explicitly asserts it
  #      is NOT the sec_ratio-less value the design doc proposed — which on
  #      the stock volume lands inside the FAT.
  #   2. the record codec: round-trip, and rejection of bad magic / version /
  #      length / a flipped payload, header or padding bit / all-zeros /
  #      garbage, plus range clamping of a CRC-valid but insane record.
  #   3. two-slot selection through config_load: newer seq wins, a torn or
  #      garbage slot loses to a good one, seq WRAPAROUND resolves correctly,
  #      both-bad keeps defaults, absent/short file disables writing.
  #   4. the write grammar, host-side under -DMMIO_MOCK: the exact
  #      WRITE SECTORS 0x30 / task-file / DRQ-out / FLUSH CACHE 0xE7 sequence
  #      ata.c emits, at the resolved LBA, with slot ALTERNATION asserted —
  #      plus that a refused save emits ZERO bus events.
  # Links the real ata.c, so the trace is the driver's, not a re-description
  # of it. What it cannot prove is that the drive obeys: see the on-device
  # bring-up procedure at the top of kernel/config.c.
  config_test = executable(
    'config_test',
    sources: ['kernel/config_test.c',
              '../kernel/config.c',
              '../ui/settings.c',      # for settings_defaults(): the host tool's
                                       # record must agree with it field-for-field
              '../fs/fat32.c',
              '../hal/hw/ata.c',
              'hw_mmio/mmio_mock.c'],
    include_directories: [hw_mmio_inc,
                          include_directories('../kernel', '../fs', '../ui')],
    c_args: ['-DMMIO_MOCK'],
    # This one was missing test_opts, so the suite's highest-stakes binary —
    # the only check of the code that WRITES to the user's disk — was the one
    # built at -Os with LTO, exactly the settings the comment at the top of
    # this file explains are wrong for a test.
    override_options: test_opts,
  )
  if py.found()
    # 5. Host/device format agreement: the fixture is produced by the REAL
    # host tool (tools/make_config.py --emit), and the test decodes it with
    # the firmware's own config_decode(). The two encoders are independent
    # implementations of one spec — offsets, field order, signedness, CRC
    # polynomial and coverage — so without this they can drift and a freshly
    # created CORECFG.DAT would be silently rejected on device, with the only
    # symptom being "settings never persist" on a user's iPod.
    corecfg_fixture = custom_target('corecfg-fixture',
      output: 'corecfg_golden.bin',
      command: [py, files('..' / '..' / 'tools' / 'make_config.py'),
                '--emit', '@OUTPUT@'])
    test('config', config_test, args: [corecfg_fixture], suite: 'unit')
  else
    test('config', config_test, suite: 'unit')
  endif

  # evlog: the on-disk event log (kernel/evlog.c) — the SECOND writer to the
  # user's disk, so it gets the config test's treatment over the same kind of
  # in-RAM volume (BytesPerSector 2048 at a non-zero partition base), with
  # CORELOG.BIN deliberately FRAGMENTED so the chain walk is load-bearing:
  #   1. the block format: header + ring-block round trips, every rejection,
  #      the slot arithmetic — and the host tool's --emit fixture decoded by
  #      the firmware's decoder (host/device format agreement, as config);
  #   2. addressing: every block's LBA against the test's own chain formula;
  #      the recorder refuses any write outside the file's clusters, any
  #      misaligned write, and any write to block 0;
  #   3. mount: fresh / absent / bad header / size disagreement / ragged /
  #      unreadable (retried) / short chain refuses blocks past it;
  #   4. the flush policy through cfg_commit's gate: idle waits for a full
  #      block and the debounce and never wakes a parked drive, forced
  #      writes a partial FINAL block and wakes first, the battery gate,
  #      one block per call, failed writes, three failures = OFF, ring
  #      overflow with its marker;
  #   5. ring order and the boot scan: wrap, remount, boot id, torn blocks
  #      at and off the cursor, an unreadable slot = OFF, the python-written
  #      ring scanned, and the 64-slot ring proving the search is O(log n).
  # Links the real cfg_commit.c and fat32.c; the write and wake are the
  # test's recorder, so no ata.c — the register grammar of a 4-sector write
  # is ata_trace_test's job.
  evlog_test = executable(
    'evlog_test',
    sources: ['kernel/evlog_test.c',
              '../kernel/evlog.c',
              '../kernel/cfg_commit.c',
              '../fs/fat32.c'],
    include_directories: [hw_mmio_inc,
                          include_directories('../kernel', '../fs')],
    override_options: test_opts,
  )
  if py.found()
    evlog_fixture = custom_target('evlog-fixture',
      output: 'evlog_golden.bin',
      command: [py, files('..' / '..' / 'tools' / 'make_log.py'),
                '--emit', '@OUTPUT@'])
    test('evlog', evlog_test, args: [evlog_fixture], suite: 'unit')
  else
    test('evlog', evlog_test, suite: 'unit')
  endif

  # otg-store: COREOTG.DAT (kernel/otg_store.c) — the THIRD writer to the
  # user's disk, so it gets the config and evlog treatment over the same kind
  # of in-RAM volume (BytesPerSector 2048 at a non-zero partition base), with
  # COREOTG.DAT deliberately FRAGMENTED so a 5120-byte slot straddles cluster
  # boundaries and slot 1 does not even start on one:
  #   1. the slot codec: round trips at 0 / 1 / 512 entries, every rejection
  #      (magic, version 0 and 2, count 513, a flipped bit in the header, an
  #      entry, the padding or the CRC), a null pair inside the count dropped
  #      — and the host tool's --emit fixture decoded by the firmware's own
  #      decoder, which is what stops the two encoders drifting into a fresh
  #      COREOTG.DAT the device silently refuses;
  #   2. addressing: every run's LBA against the test's own chain formula,
  #      with the recorder refusing any write outside the file's clusters or
  #      across one, plus the refusals (too small, a short chain, a
  #      misaligned partition base, absent);
  #   3. mount: newest seq wins, a torn slot loses, the sequence WRAP, both
  #      slots bad staying writable, an unreadable slot failing closed only
  #      when nothing else is valid, a transient read error retried;
  #   4. save: slot alternation and a failed write leaving the bookkeeping —
  #      and therefore the good slot — alone;
  #   5. the commit gate through cfg_commit with a hand clock: the debounce,
  #      the parked-drive refusal for idle AND soft, wake-before-write on a
  #      forced commit, the battery gate's one exemption, three failures.
  # Links the real cfg_commit.c, fat32.c and otg.c; the write and wake are
  # the test's recorder, so no ata.c — the register grammar of a multi-sector
  # write is ata_trace_test's job.
  otg_store_test = executable(
    'otg_store_test',
    sources: ['kernel/otg_store_test.c',
              '../kernel/otg_store.c',
              '../kernel/cfg_commit.c',
              '../library/otg.c',
              '../fs/fat32.c'],
    include_directories: [hw_mmio_inc,
                          include_directories('../kernel', '../fs')],
    override_options: test_opts,
  )
  if py.found()
    otg_fixture = custom_target('otg-fixture',
      output: 'otg_golden.bin',
      command: [py, files('..' / '..' / 'tools' / 'make_otg.py'),
                '--emit', '@OUTPUT@'])
    test('otg-store', otg_store_test, args: [otg_fixture], suite: 'unit')
  else
    test('otg-store', otg_store_test, suite: 'unit')
  endif

  # hw-console: the on-screen debug console (framebuffer + 8x8 hex font).
  # Pure rendering logic, no MMIO — verifies glyph output pixel-for-pixel.
  console_test = executable(
    'console_test',
    sources: ['hw_console/console_test.c', '../kernel/console.c'],
    include_directories: include_directories('../kernel', '../hal'),
    override_options: test_opts,
  )
  test('hw-console', console_test, suite: 'unit')

  # hw-clickwheel: the click-wheel/button/hold decode, host-side under
  # -DMMIO_MOCK. The status-word decode is pure integer math, so the mock
  # bus feeds synthetic 32-bit words (CLICKWHEEL_DATA) and a scripted hold
  # GPIO into the real clickwheel_poll() and asserts button decode, the
  # sensitivity-gated wheel delta (incl. sub-threshold accumulation and
  # wrap through 0x5F<->0x00), the valid-gate rejection, and the hold edge.
  clickwheel_test = executable(
    'clickwheel_test',
    sources: ['hw_clickwheel/clickwheel_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/clickwheel.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-clickwheel', clickwheel_test, suite: 'unit')

  # hw-lcd-present: lcd_present() streams a caller framebuffer over the
  # BCM (same path as lcd_fill) — asserts the exact 38400-word grammar
  # and pixel packing against the recording mock bus. Also links the
  # console (damage rect) so the Now Playing partials — transport band and
  # volume plate, geometry from ui/chrome.h — are pinned to their word
  # counts through the same damage -> lcd_present_rect chain main.c uses.
  lcd_present_test = executable(
    'lcd_present_test',
    sources: ['hw_mmio/lcd_present_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/lcd.c',
              '../kernel/console.c'],
    include_directories: include_directories('../hal', '../hal/hw', 'hw_mmio',
                                             '../kernel', '../ui'),
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-lcd-present', lcd_present_test, suite: 'unit')

  # hw-backlight: the GPIO-bit-banged backlight dimmer (hal/hw/backlight.c)
  # host-side under -DMMIO_MOCK. The backlight has no status register — it's
  # a bare GPIO charge-pump dimmer — so this asserts the exact ordered write
  # grammar of backlight_init (route + power + 16->32 walk + LED on),
  # backlight_set(0) (single atomic LED-off), and backlight_set(MAX) (LED-on
  # + walk to full), each op a single write to the +0x800 atomic set/clear
  # alias. Pulse widths are untraced busy-loops (device-gated timing).
  backlight_trace_test = executable(
    'backlight_trace_test',
    sources: ['hw_mmio/backlight_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/backlight.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-backlight', backlight_trace_test, suite: 'unit')

  # hw-battery: the battery gauge (PCF50605 PMU ADC over I2C) + power-state
  # (GPIO input bits), host-side under -DMMIO_MOCK. There is no clicky PMU
  # model and the device needs a logic analyzer, so this is the only
  # automated check of the battery read grammar. It exercises the new
  # i2c.c register-pointer READ path end-to-end: asserts battery_millivolts
  # emits the exact channel-select write (ADCC1=0x05) + 2-byte result read
  # (ADCS1/ADCS2) transaction stream and returns the seeded raw's mV, and
  # that power_is_external/charging read the right GPIO input reg/width and
  # decode the right bit + polarity. Scaling + %-curve are DEVICE-GATED
  # (calibrate against the real cell); the test pins the transaction shape,
  # not the on-cell accuracy.
  battery_trace_test = executable(
    'battery_trace_test',
    sources: ['hw_mmio/battery_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/battery.c',
              '../hal/hw/i2c.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-battery', battery_trace_test, suite: 'unit')

  # hw-rtc: the PCF50605 real-time clock (hal/hw/rtc.c over the same I2C
  # register-pointer path the gauge uses), host-side under -DMMIO_MOCK. The RTC
  # register map is NOT in docs/hw/ — it is datasheet-derived and unconfirmed
  # on hardware — so this suite pins everything around that uncertainty: the
  # exact read and write grammar (SC..WD, DT..YR, SC again; seven single-register
  # writes seconds-first), the torn-read retry at a second boundary, and that
  # every shape of wrong answer (bad BCD, the year-00 reset value, the NACK
  # shape where i2c_read hands back the DATA registers' own last bytes) decodes
  # as "unset" rather than as a plausible wrong date. kernel/datetime.c is
  # linked because the driver converts through it.
  rtc_trace_test = executable(
    'rtc_trace_test',
    sources: ['hw_mmio/rtc_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/rtc.c',
              '../hal/hw/i2c.c',
              '../kernel/datetime.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-rtc', rtc_trace_test, suite: 'unit')

  # hw-headphone-*: the headphone-jack insertion-detect driver
  # (hal/hw/headphone.c) — the SAME source the ARM build links — host-side
  # under -DMMIO_MOCK. The driver has three compile-time shapes and each
  # carries a promise the device cannot cheaply check, so one source builds
  # three binaries (headphone_trace_test.c picks its main() by the macros):
  #
  #   trace      (-DHEADPHONE_DETECT_TRUSTED=1): one poll is exactly one
  #              USEC_TIMER read + one GPIOA_INPUT_VAL read; bit 7 decodes with
  #              the documented polarity; and the DEBOUNCE debounces — a
  #              bouncing switch yields exactly one transition, timed from the
  #              last bounce; sub-window glitches yield none; the first sample
  #              primes without waiting; a USEC_TIMER wrap mid-window is fine.
  #   untrusted  (TRUSTED=0, what ships until the pin has been read on the
  #              device): answers -1 and never touches the bus.
  #
  # Both non-probe binaries also pin headphone_pin_cfg(), the two-read,
  # no-write accessor the About screen's on-screen probe draws from.
  #   probe      (-DHEADPHONE_PROBE=1): the pin-finding UART probe prints its
  #              config block once, nothing while inputs are static, two lines
  #              per change, honours its 20 ms sample interval, and goes silent
  #              after its event budget — it cannot flood the debug channel.
  #              Links uart.c so the bytes are counted at SER0_THR.
  headphone_trace_test = executable(
    'headphone_trace_test',
    sources: ['hw_mmio/headphone_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/headphone.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK', '-DHEADPHONE_DETECT_TRUSTED=1'],
    override_options: test_opts,
  )
  test('hw-headphone-trace', headphone_trace_test, suite: 'unit')

  # TRUSTED=0 is spelled out rather than inherited from the header default.
  # The bench flips that default to 1 the moment the polarity is read off the
  # About screen, and an inherited default would quietly turn this binary into
  # a SECOND trusted build — main() would compile the trusted branch, the
  # suite would stay green, and the "-1 and not one bus cycle" promise that is
  # the whole reason this binary exists would stop being tested by anything.
  headphone_untrusted_test = executable(
    'headphone_untrusted_test',
    sources: ['hw_mmio/headphone_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/headphone.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK', '-DHEADPHONE_DETECT_TRUSTED=0'],
    override_options: test_opts,
  )
  test('hw-headphone-untrusted', headphone_untrusted_test, suite: 'unit')

  headphone_probe_test = executable(
    'headphone_probe_test',
    sources: ['hw_mmio/headphone_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/headphone.c',
              '../hal/hw/uart.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK', '-DHEADPHONE_DETECT_TRUSTED=1',
             '-DHEADPHONE_PROBE=1'],
    override_options: test_opts,
  )
  test('hw-headphone-probe', headphone_probe_test, suite: 'unit')

  # hw-volume: the WM8758 output-volume HAL (hal/hw/volume.c) over the
  # reused i2c.c write path, host-side under -DMMIO_MOCK. Volume is not
  # modelled by clicky and the device needs a logic analyzer, so this is
  # the automated check of the percent->register policy: the PURE
  # percent->OUT1VOL mapping (monotonic gain, clamping, 0%=mute,
  # 100%=0 dB/0x39 never +6 dB) plus hal_volume_set's L-then-R(+VU)
  # two-write codec grammar and hal_volume_get round-trip.
  volume_trace_test = executable(
    'volume_trace_test',
    sources: ['hw_mmio/volume_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/volume.c',
              '../hal/hw/i2c.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-volume', volume_trace_test, suite: 'unit')

  # ------------------------------------------------------------------
  # Tests added by the build/test hardening pass. Each covers a surface
  # that previously had none; several assert the DOCUMENTED contract and
  # mark the gaps against today's code as expected failures (tests/xfail.h)
  # rather than being weakened until they pass. Run the suite with
  # CORE_TEST_STRICT_XFAIL=1 to see whether those gaps have been closed.
  # ------------------------------------------------------------------

  # power-standby: the single most dangerous write in the firmware — the
  # PCF50605 GOSTDBY latch. Getting OOCC1 wrong (wake bits dropped, wrong
  # register, wrong device) leaves an iPod that cannot be powered on again
  # without disassembly. battery.c and volume.c, which can at worst misreport
  # a percentage, both had trace tests over this same i2c_send path; this one
  # had none. Asserts the exact transaction, plus the invariants restated
  # independently of event order so a bounded-retry rewrite doesn't break it.
  # power_standby() deliberately never returns, so the test escapes via the
  # mock bus's post-access hook (and a watchdog for the path that strobes
  # nothing at all).
  power_trace_test = executable(
    'power_trace_test',
    sources: ['hw_mmio/power_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/power.c',
              '../hal/hw/i2c.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-power-standby', power_trace_test, suite: 'unit')

  # hw-ata: the PIO ATA driver (hal/hw/ata.c) — the code every music byte,
  # FAT sector and settings save goes through — host-side under -DMMIO_MOCK.
  # Its only host coverage used to be two happy-path cases misfiled in
  # hw-audio (init with RDY pre-set, one read with RDY|DRQ pre-set so no poll
  # ever spun). Those moved here, joined by what was missing: both bounded
  # polls proven to spin and to give up after exactly their budget; the timed
  # DRQ deadline; the ERR path with the recovery grammar (ERROR latched before
  # the reset, residual DRQ drained, soft reset) that stops a retry returning
  # shifted data as success; the >256-sector command split; standby/wakeup
  # and the parked flag; the write+flush grammar with every data word
  # checked and its failure paths routed through the same recovery; and the
  # LBA28 guard. clicky models no drive, so the device is the only other
  # place any of this runs.
  ata_trace_test = executable(
    'ata_trace_test',
    sources: ['hw_ata/ata_trace_test.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/ata.c'],
    include_directories: hw_mmio_inc,
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-ata', ata_trace_test, suite: 'unit')

  # hw-audio-pingpong: the ping-pong PCM buffer state machine in
  # hal/hw/audio.c. audio_trace_test asserts the register grammar of the
  # driver chain but never calls hal_audio_start / audio_dma_isr /
  # hal_audio_stop, so the code that decides which bytes reach the DAC was
  # untested. Registers a counting source and drives synthetic completions:
  # asserts the two buffers strictly alternate, that audio is neither
  # repeated nor dropped across completions, that a short source read
  # zero-pads exactly the tail, and (as a documented expected failure) that
  # stop-then-start resumes where it left off. Written against hal/hal.h's
  # contract, not the buffer size — that is a tuning knob and the test
  # discovers it at runtime.
  audio_pingpong_test = executable(
    'audio_pingpong_test',
    sources: ['hw_audio/audio_pingpong_test.c',
              'hw_audio/audio_test_stubs.c',
              'hw_mmio/mmio_mock.c',
              '../hal/hw/audio.c',
              '../hal/hw/i2c.c',
              '../hal/hw/wm8758.c',
              '../hal/hw/i2s.c',
              '../hal/hw/dma.c'],
    include_directories: [hw_mmio_inc, include_directories('../kernel', '.')],
    c_args: ['-DMMIO_MOCK'],
    override_options: test_opts,
  )
  test('hw-audio-pingpong', audio_pingpong_test, suite: 'unit')

  # names: the library's name handling (core/library/names.c) — the SAME
  # source the ARM build links into core.elf. Every function in it was a
  # `static` in kernel/main.c, which meson builds only for target == 'hw', so
  # the display-name copy every row and queue entry is made by, the
  # "Artist - Album" split, the extension classifier and the Now Playing
  # formatters had never been compiled by the host. Sentinel-guarded buffers
  # prove the NAME_MAX bounds; the UTF-8 decoder under the locator hash is
  # driven through overlongs, surrogates and truncation; one XFAIL records
  # that classify_ext matches any extension that merely STARTS with "flac".
  names_test = executable(
    'names_test',
    sources: ['library/names_test.c', '../library/names.c'],
    include_directories: include_directories('.'),
    override_options: test_opts,
  )
  test('names', names_test, suite: 'unit')

  # fold: the search fold (core/library/fold.c) — the SAME source the ARM
  # build links into core.elf. It exists because name_hash() must NOT grow a
  # diacritic rule (its output is the on-disk locator, computed independently
  # by tools/build_index.py and pinned on both sides), and the price of a
  # second folder is that it has to AGREE with the first on the rules they
  # share — which §4 asserts through name_hash itself rather than by reading
  # both functions. The rest is the 192-entry table, spot-checked at every
  # seam including the two non-letters inside it, plus fold_ascii's bounds
  # under sentinels and the 1:1 codepoint-to-byte property ui/search.c relies
  # on, checked over the whole BMP.
  fold_test = executable(
    'fold_test',
    sources: ['library/fold_test.c', '../library/fold.c', '../library/names.c'],
    include_directories: include_directories('../library', '.'),
    override_options: test_opts,
  )
  test('fold', fold_test, suite: 'unit')

  # playlist: the Playlists read path (core/library/playlist.c) — the SAME
  # source the ARM build links. Lists <library root>/Playlists/*.m3u8 and
  # resolves one into playable rows over the real fs/m3u.c + fs/fat32.c, on
  # a hand-built in-RAM volume with VFAT long names: every entry shape a
  # desktop tool writes, every way an entry fails (missing, a folder, not
  # audio, a read error) as a COUNT, the row and playlist caps reported, and
  # an unreadable playlist file as the one hard error.
  playlist_test = executable(
    'playlist_test',
    sources: ['library/playlist_test.c', '../library/playlist.c',
              '../library/names.c', '../library/otg.c', '../library/otg_slot.c',
              '../lib/mem.c', '../fs/m3u.c', '../fs/fat32.c'],
    include_directories: include_directories('.'),
    override_options: test_opts,
  )
  test('playlist', playlist_test, suite: 'unit')

  # otg: the On-The-Go LIVE list (core/library/otg.c) — the fixed 512-entry
  # array of (folder_hash, file_hash) locator pairs the user builds by holding
  # Select. Pure: no disk, no fixture. Pins what the UI leans on — the count
  # is the number of presses, the order is insertion order, a full list
  # refuses rather than wraps, the null pair (what the on-disk padding is
  # made of) is never stored, and `gen` moves exactly once per ACCEPTED
  # change, which is what tells a torn saved playlist from an intact one.
  otg_test = executable(
    'otg_test',
    sources: ['library/otg_test.c', '../library/otg.c'],
    include_directories: include_directories('.'),
    override_options: test_opts,
  )
  test('otg', otg_test, suite: 'unit')

  # otg-slot: the five SAVED On-The-Go playlists (core/library/otg_slot.c) —
  # the FOURTH writer to the user's disk, and the only one whose file is read
  # back through fs/fat32.c's caches. On an in-RAM volume with the device's
  # geometry (BytesPerSector 2048, one FS-sector per cluster, a non-zero
  # partition base) and On-The-Go 1.m3u8 deliberately FRAGMENTED, so a
  # 4096-byte staging write is always two cluster runs:
  #   1. naming (which files are slots at all) and the one-sector probe that
  #      tells empty from used from damaged from foreign;
  #   2. playlist_scan's hide-empty-slots filter: the five slot files always
  #      exist, so without it the Playlists screen shows five playlists
  #      nobody made;
  #   3. the EXACT BYTES a save puts on the disk — header, entries read back
  #      out of the directory entries, trailer, newline padding to the last
  #      byte — and the write ORDER, with stage 0 LAST, which is the whole
  #      tear-detection argument;
  #   4. a row that cannot be named or would exceed M3U_PATH_MAX counted, not
  #      silently dropped; truncation; every refusal;
  #   5. the parse straight after the save reading what was just written,
  #      which it does only because otg_slot_save() calls fat32_cache_drop().
  # Links the real playlist.c and m3u.c, so the round trip is the reader the
  # device uses and not a re-description of it.
  otg_slot_test = executable(
    'otg_slot_test',
    sources: ['library/otg_slot_test.c', '../library/otg_slot.c',
              '../library/otg.c', '../library/playlist.c', '../library/names.c',
              '../lib/mem.c', '../fs/m3u.c', '../fs/fat32.c'],
    include_directories: include_directories('../hal/hw', '.'),
    override_options: test_opts,
  )
  test('otg-slot', otg_slot_test, suite: 'unit')

  # name-hash: the library locator hash. It exists twice — in
  # library/names.c (device) and in tools/build_index.py (host) — and it is
  # the ONLY thing binding a CORELIB.IDX record to its file on disk. If the
  # two disagree the track does not error, it silently stops resolving.
  # Compiles the real names.c and asserts a golden vector table covering
  # ASCII/case, Latin-1, smart quotes, dashes, punctuation, CJK and astral
  # codepoints. The Python half runs in hw-name-hash-parity below.
  name_hash_test = executable(
    'name_hash_test',
    sources: ['kernel/name_hash_test.c', '../library/names.c'],
    include_directories: include_directories('kernel', '.'),
    override_options: test_opts,
  )
  test('name-hash', name_hash_test, suite: 'unit')

  # resume: which library song the boot path may re-open for a saved resume
  # position (app/resume_match.c resume_find_song). The rest of the resume feature
  # degrades gracefully — a missed capture loses a position, a rejected record
  # means "start from the menu" — but this is the one answer that is ACTED ON,
  # so a wrong one wakes the device playing somebody else's track. Covers the
  # happy path, every stale case (deleted / unindexed / unresolved / empty
  # library / empty locator), and the ambiguity rules: duplicate filenames are
  # disambiguated by the saved track LENGTH, and decline outright when the
  # length cannot choose, at exactly the 2 s slop. Links the real function
  # (app/resume_match.c, the same source core.elf links), the real
  # library/names.c locator hash it is fed, and the queue-context seam (which
  # list a view is, the seeded Shuffle Songs order, what a capture stores)
  # is the real header-only kernel/resume_ctx.h.
  resume_test = executable(
    'resume_test',
    sources: ['kernel/resume_test.c', '../app/resume_match.c',
              '../library/names.c'],
    include_directories: include_directories('kernel', '.'),
    override_options: test_opts,
  )
  test('resume', resume_test, suite: 'unit')

  # idx: the CORELIB.IDX header validation and record CRC (core/library/idx.c)
  # — the SAME source the ARM build links into core.elf. The loader used to
  # read the magic and the record size and trust the rest — the version bytes
  # were never looked at and nothing checked that the file held the records it
  # claimed, so a half-copied index or a future layout loaded as plausible
  # garbage. Covers the CRC against its published check value and
  # batch-splitting, every accepted header shape (v1 without CRC, v2 with),
  # and each refusal: magic, unknown version, record size, a truncated or
  # padded file, a count that wraps the size arithmetic. index-loader (the
  # headless firmware) checks that app/library.c's loader actually uses these.
  idx_test = executable(
    'idx_test',
    sources: ['library/idx_test.c', '../library/idx.c'],
    include_directories: include_directories('.'),
    override_options: test_opts,
  )
  test('idx', idx_test, suite: 'unit')

  # cfg-commit: the settings-save commit gate (core/kernel/cfg_commit.c) —
  # the SAME source the ARM build links. It decides when a pending settings
  # change becomes the firmware's one disk write: the debounce, the "don't
  # spin the platters up for 1 KB under a live player" refusal, the battery
  # gate and its DISKSAFE exemption, and — the two it got wrong while it was
  # a static in main.c — that a write into a PARKED drive is preceded by a
  # wake, and that a write that FAILS leaves the change pending for a retry
  # (one debounce later, bounded) instead of discarding it.
  cfg_commit_test = executable(
    'cfg_commit_test',
    sources: ['kernel/cfg_commit_test.c', '../kernel/cfg_commit.c'],
    include_directories: include_directories('.'),
    override_options: test_opts,
  )
  test('cfg-commit', cfg_commit_test, suite: 'unit')

  # datetime: the civil<->epoch calendar (core/kernel/datetime.c) — the SAME
  # source the ARM build links into core.elf. The clock's only purely
  # arithmetic part, and the only one that can be settled COMPLETELY off the
  # device, so it is: a hand table of dates derived outside this codebase (the
  # epoch origin, both sides of 29 February in 2000 and 2004, the signed
  # 32-bit roll, the last second of 2099) and then an EXHAUSTIVE walk of all
  # 36 525 days from 2000-01-01 to 2099-12-31 in both directions, at both ends
  # of each day, against an independently accumulated epoch and weekday. Plus
  # the 12/24-hour formatter's edge hours and the local-offset conversion.
  datetime_test = executable(
    'datetime_test',
    sources: ['kernel/datetime_test.c', '../kernel/datetime.c'],
    include_directories: include_directories('../kernel', '.'),
    override_options: test_opts,
  )
  test('datetime', datetime_test, suite: 'unit')

  # chargestat: the charge trend record (core/kernel/chargestat.c) the
  # Battery page and the charging screen's caption read — session since the
  # last plug edge, one reading a minute for the last hour. Pure: the clock is
  # passed in, so every case is exact microsecond stamps and exact millivolts,
  # including the ring's wrap at sixty and the timer's wrap at 2^32.
  chargestat_test = executable(
    'chargestat_test',
    sources: ['kernel/chargestat_test.c', '../kernel/chargestat.c'],
    include_directories: include_directories('../kernel', '.'),
    override_options: test_opts,
  )
  test('chargestat', chargestat_test, suite: 'unit')

  # idlesleep: the idle-sleep policy (core/kernel/idlesleep.c) — nothing
  # playing and no input for two minutes puts the device into the suspend
  # that a PLAY hold enters, and so onto its 30-minute escalation to a PMU
  # standby. Pure, so the host runs the SAME source the ARM build links
  # through a script of main-loop passes. Written against the 2026-09-24
  # drain log, where a paused device sat awake for twelve hours.
  idlesleep_test = executable(
    'idlesleep_test',
    sources: ['kernel/idlesleep_test.c', '../kernel/idlesleep.c'],
    include_directories: include_directories('../kernel', '.'),
    override_options: test_opts,
  )
  test('idlesleep', idlesleep_test, suite: 'unit')

  # drivepower: when the drive may be parked and when it must be held up
  # (core/kernel/drivepower.c) — run_ui's idle spin-down, lock park, refused-
  # STANDBY retry and browsing hold, the player's burst park, and the park
  # accounting in the `core: ui` line. Pure, so the host runs the SAME source
  # the ARM build links, every threshold to the microsecond and across the
  # 32-bit timer wrap.
  drivepower_test = executable(
    'drivepower_test',
    sources: ['kernel/drivepower_test.c', '../kernel/drivepower.c'],
    include_directories: include_directories('../kernel', '.'),
    override_options: test_opts,
  )
  test('drivepower', drivepower_test, suite: 'unit')

  # backlightpolicy: when an idle screen dims and goes out, and when the core
  # drops to 30 MHz behind it (core/kernel/backlightpolicy.c) — run_ui's
  # dim/off timing, the "never" setting, the wake on input, playback's hold
  # on the clock, and the boost refcount's balance under a random walk of
  # passes, inputs and suspends. Pure, so the host runs the SAME source the
  # ARM build links, to the microsecond and across the 32-bit timer wrap.
  backlightpolicy_test = executable(
    'backlightpolicy_test',
    sources: ['kernel/backlightpolicy_test.c', '../kernel/backlightpolicy.c'],
    include_directories: include_directories('../kernel', '.'),
    override_options: test_opts,
  )
  test('backlightpolicy', backlightpolicy_test, suite: 'unit')

  # coverpump: how many album covers the album list may read this pass
  # (core/app/coverpump.c) — parked and locked, parked under a recently
  # moved wheel, moving, settled, the 60 ms rate limit with a song loaded,
  # all across the 32-bit timer wrap. Pure, so the host runs the SAME
  # source the ARM build links.
  coverpump_test = executable(
    'coverpump_test',
    sources: ['app/coverpump_test.c', '../app/coverpump.c'],
    include_directories: include_directories('../app', '.'),
    override_options: test_opts,
  )
  test('coverpump', coverpump_test, suite: 'unit')

  # animpace: when run_ui's now-playing bars (110 ms) and marquee (33 ms) may
  # step (core/app/animpace.c), at the boundary microsecond and across the
  # 32-bit timer wrap. Pure, so the host runs the SAME source the ARM build
  # links.
  animpace_test = executable(
    'animpace_test',
    sources: ['app/animpace_test.c', '../app/animpace.c'],
    include_directories: include_directories('../app', '.'),
    override_options: test_opts,
  )
  test('animpace', animpace_test, suite: 'unit')

  # presentpace: how far apart run_ui's UI presents must be while a song is
  # loaded (4x the last present's cost, clamped to 20-150 ms) and whether the
  # next one is due (core/app/presentpace.c), at the boundary microsecond and
  # across the 32-bit timer wrap. Pure, so the host runs the SAME source the
  # ARM build links.
  presentpace_test = executable(
    'presentpace_test',
    sources: ['app/presentpace_test.c', '../app/presentpace.c'],
    include_directories: include_directories('../app', '.'),
    override_options: test_opts,
  )
  test('presentpace', presentpace_test, suite: 'unit')

  # gesturepace: run_ui's Now Playing SELECT (tap / 450 ms hold) and the
  # wheel scrubber's commit (400 ms quiet) and lapse (4 s)
  # (core/app/gesturepace.c), at the boundary microsecond and across the
  # 32-bit timer wrap. Pure, so the host runs the SAME source the ARM build
  # links.
  gesturepace_test = executable(
    'gesturepace_test',
    sources: ['app/gesturepace_test.c', '../app/gesturepace.c'],
    include_directories: include_directories('../app', '.'),
    override_options: test_opts,
  )
  test('gesturepace', gesturepace_test, suite: 'unit')

  # timesync: what the firmware does at boot with the clock stamp the host
  # leaves in CORECFG.DAT (core/kernel/timesync.c), and the software clock that
  # carries the time between the rare RTC reads (core/kernel/wallclock.c) —
  # both the SAME sources the ARM build links. Neither is testable on the
  # device: the decision's two failure modes (applying a stale stamp on every
  # boot, a lost mark making a stamp immortal) only appear across boots days
  # apart, and the wallclock's whole difficulty is the 1 MHz counter's ~71.6
  # minute wrap, which a two-hour run here crosses twice in milliseconds.
  timesync_test = executable(
    'timesync_test',
    sources: ['kernel/timesync_test.c', '../kernel/timesync.c',
              '../kernel/wallclock.c'],
    include_directories: include_directories('../kernel', '.'),
    override_options: test_opts,
  )
  test('timesync', timesync_test, suite: 'unit')

  # sort: the stable index-array merge sort (core/library/sort.c) every
  # alphabetised list is built with — the SAME source the ARM build links.
  # main.c's only evidence for it was a comment saying it had been checked
  # against a reference once. Compares against a stable insertion sort over
  # the same keys — results must be IDENTICAL, so tie order is asserted, not
  # just ordering — over many sizes (non-powers of two leave a short final
  # run at every width), tie densities from all-equal to all-distinct, and
  # the full LIB_MAX_SONGS; sentinels bracket both arrays; the compare
  # counts out-of-range indices and the O(n log n) bound.
  sort_test = executable(
    'sort_test',
    sources: ['library/sort_test.c', '../library/sort.c'],
    include_directories: include_directories('.'),
    override_options: test_opts,
  )
  test('sort', sort_test, suite: 'unit')

  # player-queue: the queue / auto-advance / repeat / shuffle logic of
  # core/player/player.c — 753 lines with no test at all, and the part users
  # notice when it is wrong (a queue that stops a track early, a Repeat All
  # that doesn't wrap, a Shuffle that replays what just played, a broken file
  # that stalls instead of being skipped). The REAL player.c is compiled
  # unmodified; its disk, codec and DAC are the controllable fakes in
  # player_test_stubs.c, and the real pcm_ring.c is linked because the
  # player's use of the ring is part of what is under test. Which entry the
  # player chose is read back from the cluster the decoder was opened on, so
  # the assertions are about the file that would actually play.
  player_queue_test = executable(
    'player_queue_test',
    sources: ['player/player_queue_test.c',
              'player/player_test_stubs.c',
              'hw_mmio/mmio_mock.c',
              '../player/player.c',
              '../kernel/drivepower.c',
              '../kernel/pcm_ring.c'],
    include_directories: include_directories(
      '../player', '../hal', '../hal/hw', '../fs', '../kernel',
      '../codecs', '../codecs/dr_flac', '../codecs/pvmp3',
      'hw_mmio', 'player', '.'),
    c_args: ['-DMMIO_MOCK', '-DCORE_FREESTANDING'],
    override_options: test_opts,
  )
  test('player-queue', player_queue_test, suite: 'unit')

  # player-shuffle: the shuffle order as a VALUE — a pure function of the
  # (seed, keep) pair the player records for every deal, so the resume path
  # can save 6 bytes and deal the same "what plays next" back after a power
  # cut. Same fakes as player-queue; the mock USEC timer is the player's only
  # entropy, so every sequence asserted here is fixed, not a coin toss.
  player_shuffle_test = executable(
    'player_shuffle_test',
    sources: ['player/player_shuffle_test.c',
              'player/player_test_stubs.c',
              'hw_mmio/mmio_mock.c',
              '../player/player.c',
              '../kernel/drivepower.c',
              '../kernel/pcm_ring.c'],
    include_directories: include_directories(
      '../player', '../hal', '../hal/hw', '../fs', '../kernel',
      '../codecs', '../codecs/dr_flac', '../codecs/pvmp3',
      'hw_mmio', 'player', '.'),
    c_args: ['-DMMIO_MOCK', '-DCORE_FREESTANDING'],
    override_options: test_opts,
  )
  test('player-shuffle', player_shuffle_test, suite: 'unit')

  # player-album: Shuffle Albums — the deal whose unit is an ALBUM. The
  # fixture interleaves three albums in the queue AND scrambles their track
  # numbers, so a pass that only regroups (or only reorders) fails it. Same
  # fakes as player-queue; what is asserted is the sequence of files that
  # would actually play, never the order array.
  player_album_test = executable(
    'player_album_test',
    sources: ['player/player_album_test.c',
              'player/player_test_stubs.c',
              'hw_mmio/mmio_mock.c',
              '../player/player.c',
              '../kernel/drivepower.c',
              '../kernel/pcm_ring.c'],
    include_directories: include_directories(
      '../player', '../hal', '../hal/hw', '../fs', '../kernel',
      '../codecs', '../codecs/dr_flac', '../codecs/pvmp3',
      'hw_mmio', 'player', '.'),
    c_args: ['-DMMIO_MOCK', '-DCORE_FREESTANDING'],
    override_options: test_opts,
  )
  test('player-album', player_album_test, suite: 'unit')

  # player-clock: the reported position against what can be heard. The DMA
  # feeder pulls whole ping-pong buffers out of the PCM ring, two of which are
  # in flight inside the HAL at any time, so "consumed from the ring" runs
  # 186..372 ms ahead of the DAC. The gapless hand-over used to present the
  # next track (and re-anchor its clock) on the consumed count. Same fakes as
  # player-queue; stub_drain() IS the feeder, so pulls are counted exactly.
  player_clock_test = executable(
    'player_clock_test',
    sources: ['player/player_clock_test.c',
              'player/player_test_stubs.c',
              'hw_mmio/mmio_mock.c',
              '../player/player.c',
              '../kernel/drivepower.c',
              '../kernel/pcm_ring.c'],
    include_directories: include_directories(
      '../player', '../hal', '../hal/hw', '../fs', '../kernel',
      '../codecs', '../codecs/dr_flac', '../codecs/pvmp3',
      'hw_mmio', 'player', '.'),
    c_args: ['-DMMIO_MOCK', '-DCORE_FREESTANDING'],
    override_options: test_opts,
  )
  test('player-clock', player_clock_test, suite: 'unit')

  if py.found()
    # fat32-corrupt: the FAT32 reader against deliberately broken volumes.
    # fat32_test is entirely happy-path, yet this parser consumes whatever is
    # on a user's disk. Each image is one realistic way that goes wrong — a
    # looping FAT chain, cluster numbers outside the data region, a genuine
    # FAT16 boot sector, LFN runs with a mismatched checksum or no 8.3 entry,
    # and a volume truncated mid-transfer — and the assertion is always the
    # same: fail cleanly and bounded, never hang, never read out of bounds.
    # Boundedness is measured by a counting block device rather than a
    # timeout, so a non-terminating walk is a deterministic finding.
    fat32_corrupt_imgs = []
    foreach v : ['good', 'cyclic-fat', 'oob-cluster', 'fat16-bpb',
                 'orphan-lfn', 'truncated', 'long-lfn']
      fat32_corrupt_imgs += custom_target('fat32-img-' + v,
        output: v + '.img',
        command: [py, files('scripts' / 'make_fat32_image.py'),
                  '@OUTPUT@', '--variant', v])
    endforeach

    fat32_corrupt_test = executable('fat32_corrupt_test',
      sources: ['fs/fat32_corrupt_test.c', '../fs/fat32.c'],
      include_directories: include_directories('../fs', '.'),
      override_options: test_opts)
    test('fat32-corrupt', fat32_corrupt_test,
         args: [meson.current_build_dir()],
         depends: fat32_corrupt_imgs,
         suite: 'unit')

    # hw-name-hash-parity: the Python half of the locator-hash test —
    # tools/build_index.py against the same golden vectors the C test
    # (name-hash, above, on the real library/names.c) asserts.
    test('hw-name-hash-parity', py,
         args: [meson.current_source_dir() / 'scripts' /
                'check_name_hash_parity.py'],
         suite: 'unit')

    # build-index: the host tool that writes CORELIB.IDX, run over a synthetic
    # tree with ffprobe stubbed. Pins the v2 header and CRC the device
    # verifies, the filename enumeration the files on the device were named
    # by, and the track-number rules (tags first; a year or an artist's
    # leading digits are not a track number; disc tags are read).
    test('build-index', py,
         args: [meson.current_source_dir() / 'scripts' /
                'check_build_index.py'],
         suite: 'unit')

    # check-move: the move checker a split PR runs (scripts/check_move.py,
    # docs/testing-split.md), against a throwaway git history: a verbatim
    # move passes; an edited, reordered or dropped line is reported.
    git_prog = find_program('git', required: false)
    if git_prog.found()
      test('check-move', py,
           args: [meson.current_source_dir() / 'scripts' /
                  'check_move_test.py'],
           suite: 'unit')
    endif

    # make-log: the host half of the on-disk event log (tools/make_log.py).
    # Round-trips a synthesized ring through --dump: blocks come back in
    # sequence order regardless of the slot the ring put them in, an
    # overwritten or torn block is reported as a gap, boot boundaries and
    # the FINAL flag show, a bad header is refused. The device side of the
    # same format is tests/kernel/evlog_test.c, which decodes this tool's
    # --emit fixture with the firmware's decoder.
    test('make-log', py,
         args: [meson.current_source_dir() / '..' / '..' / 'tools' /
                'make_log.py', '--selftest'],
         suite: 'unit')

    # make-otg: the host half of BOTH On-The-Go formats (tools/make_otg.py).
    # Round-trips the COREOTG.DAT slot codec (including every rejection, the
    # dropped null pair and the sequence wrap) and the slot-playlist bytes
    # (the fixed-width directive and trailer, the newline padding, a torn
    # file read as damaged, a foreign one read as foreign). The DEVICE side
    # of the same two formats is tests/kernel/otg_store_test.c and
    # tests/library/otg_slot_test.c; this tool's --emit fixture is what the
    # first of those decodes with the firmware's decoder.
    test('make-otg', py,
         args: [meson.current_source_dir() / '..' / '..' / 'tools' /
                'make_otg.py', '--selftest'],
         suite: 'unit')

    # pack-ipod: the .ipod packer `make ipod` runs (tools/pack_ipod.py) —
    # header layout and the "ipvd" seed-5 checksum against a golden vector,
    # the 32-bit wrap, every read-side and plausibility refusal, and the
    # atomic write's overwrite guard. Ported from the desktop app's Go
    # packer and checked byte-identical to it before the app left the repo.
    test('pack-ipod', py,
         args: [meson.current_source_dir() / '..' / '..' / 'tools' /
                'pack_ipod.py', '--selftest'],
         suite: 'unit')
  endif
  # ---- the headless firmware ---------------------------------------------
  #
  # firmware-walk: the REAL kernel/main.c — boot, library, browse, play,
  # pause (the v0.2.2 frozen bars), Settings, idle-sleep, suspend, wake and the
  # 30-minute PMU escalation, then a second power-on of the disk the first
  # session wrote (settings/evlog/resume persisted; the resume-stall shape) —
  # on the host, booted from a FAT32 disk image the repo's own tools build,
  # driven by a scripted click wheel in deterministic fake time and asserted
  # on the framebuffer, the UART transcript and the hardware timeline. The
  # backend is hal/headless/ (fakes of the hw driver APIs main.c calls, at the
  # hw/mmio.h seam); everything else is the firmware's own source, compiled
  # with the same -DMMIO_MOCK the hw_mmio trace tests use. Every write is
  # fenced to the pre-allocated files' extents. docs/testing-headless.md.
  py_hl = find_program('python3', required: false)
  thread_dep = dependency('threads')
  if py_hl.found()
    headless_disk = custom_target('headless-disk',
      output: ['headless_disk.img', 'headless_disk.img.ranges'],
      command: [py_hl, files('scripts' / 'make_headless_disk.py'),
                '--vectors', vectors_dir, '--out', '@OUTPUT0@'],
      depend_files: files('../../tools/build_index.py',
                          '../../tools/make_config.py',
                          '../../tools/make_log.py',
                          '../../tools/make_otg.py'))
    # The same builder with --library az: the stock library plus long A-Z
    # lists (Artists 48 rows, Songs 146, Genres 47), for az-overlay alone.
    # Every other headless test boots the stock disk above.
    headless_disk_az = custom_target('headless-disk-az',
      output: ['headless_disk_az.img', 'headless_disk_az.img.ranges'],
      command: [py_hl, files('scripts' / 'make_headless_disk.py'),
                '--vectors', vectors_dir, '--out', '@OUTPUT0@',
                '--library', 'az'],
      depend_files: files('../../tools/build_index.py',
                          '../../tools/make_config.py',
                          '../../tools/make_log.py',
                          '../../tools/make_otg.py'))

    headless_fw_src = files(
      '../kernel/main.c', '../kernel/console.c', '../kernel/pcm_ring.c',
      '../kernel/config.c', '../kernel/cfg_commit.c', '../kernel/evlog.c',
      '../kernel/otg_store.c', '../kernel/datetime.c', '../kernel/timesync.c',
      '../kernel/wallclock.c', '../kernel/chargestat.c', '../kernel/idlesleep.c',
      '../kernel/drivepower.c', '../kernel/backlightpolicy.c',
      '../fs/fat32.c', '../fs/m3u.c',
      '../player/player.c',
      '../codecs/arena.c', '../codecs/readahead.c', '../codecs/diskbuf.c',
      '../codecs/flac_meta.c',
      '../ui/text.c', '../ui/thumb.c', '../ui/chrome.c', '../ui/wheel.c',
      '../ui/letterindex.c', '../ui/search.c', '../ui/keyhold.c',
      '../ui/gesture.c', '../ui/sleeptimer.c', '../ui/jackwatch.c',
      '../ui/screen_charging.c', '../ui/screen_battery.c', '../ui/artcache.c',
      '../ui/settings.c', '../ui/screen_settings.c', '../ui/palette.c',
      '../ui/eq.c', '../ui/settime.c',
      '../library/names.c', '../library/idx.c', '../library/sort.c',
      '../library/playlist.c', '../library/fold.c', '../library/otg.c',
      '../library/otg_slot.c',
      '../hal/hw/battery.c', '../hal/hw/rtc.c',
      '../hal/headless/headless_hw.c',
    ) + app_sources   # core/app/meson.build: compiled exactly as main.c is
    headless_inc = include_directories(
      '..', '../hal', '../hal/hw', '../hal/headless', '../kernel',
      '../codecs', '../codecs/dr_flac', '../codecs/pvmp3', '.')

    # The firmware + backend once, for the test and the hand driver.
    headless_fw_lib = static_library(
      'core_headless_fw',
      sources: headless_fw_src + files('headless/hl_screen.c')
               + [core_version_h, core_version_tag_h],
      include_directories: headless_inc,
      c_args: ['-DMMIO_MOCK', '-DCORE_FREESTANDING'],
      dependencies: [flac_dep, mp3_dep, meta_text_dep, thread_dep],
      override_options: test_opts,
    )
    headless_fw_dep = declare_dependency(
      link_with: headless_fw_lib,
      include_directories: headless_inc,
      dependencies: [flac_dep, mp3_dep, meta_text_dep, m_dep, thread_dep],
    )
    firmware_walk_test = executable(
      'firmware_walk_test',
      sources: ['headless/walk_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    # Not a test: `headless_explore DISK cmd...` drives the same firmware by
    # hand and writes screenshots (tests/headless/explore.c).
    executable(
      'headless_explore',
      sources: ['headless/explore.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    playlist_index_test = executable(
      'playlist_index_test',
      sources: ['headless/playlist_index_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('playlist-index', playlist_index_test,
         args: [headless_disk[0].full_path()],
         depends: [headless_disk],
         timeout: 120,
         suite: 'unit')
    drive_park_test = executable(
      'drive_park_test',
      sources: ['headless/drive_park_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('drive-park', drive_park_test,
         args: [headless_disk[0].full_path()],
         depends: [headless_disk],
         timeout: 120,
         suite: 'unit')
    # index-loader: the REAL library_load_index() (app/library.c) on damaged
    # copies of the A-Z disk's CORELIB.IDX — a directory entry padded or
    # truncated against the header (refused: size, which only the entry's
    # size passed to idx_header_parse can show), a flipped record byte
    # (refused: crc), a cluster chain cut short (refused: read, never a
    # partial library), a drive read error once (retried, loads) and for good
    # (refused, a disk error: no scan fallback). idx_test covers the
    # validators; this covers the loader using them
    # (headless/index_loader_test.c).
    index_loader_test = executable(
      'index_loader_test',
      sources: ['headless/index_loader_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('index-loader', index_loader_test,
         args: [headless_disk_az[0].full_path()],
         depends: [headless_disk_az],
         timeout: 180,
         suite: 'unit')
    # low-battery: the REAL battery_refresh() on the headless PMU ADC — the
    # DISKSAFE flush + park + modal, the write gate's deferrals, the 3600 mV
    # hysteresis, and the SHUTOFF goodbye + PMU standby
    # (headless/low_battery_test.c).
    low_battery_test = executable(
      'low_battery_test',
      sources: ['headless/low_battery_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('low-battery', low_battery_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 120,
         suite: 'unit')
    # otg-walk: On-The-Go through the UI — hold-to-add (album and track),
    # the On-The-Go screen, remove, Save into a slot, the slot opened from
    # Playlists (right files, right order), Delete, and the live list bound
    # again after a second power-on. The app-level code the otg / otg-slot /
    # otg-store unit tests do not link (headless/otg_walk_test.c).
    otg_walk_test = executable(
      'otg_walk_test',
      sources: ['headless/otg_walk_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('otg-walk', otg_walk_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 180,
         suite: 'unit')
    # search-walk: every kind of Search hit (artist, album, song, playlist)
    # opened with SELECT and played with PLAY — the screen and row it lands
    # on, MENU back to the results, the track and queue position that start.
    # The search_open_hit / search_play_hit glue the search unit test (which
    # links ui/search.c alone) never runs (headless/search_walk_test.c).
    search_walk_test = executable(
      'search_walk_test',
      sources: ['headless/search_walk_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('search-walk', search_walk_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 180,
         suite: 'unit')
    # row-hold: holding SELECT on every kind of list row — Songs, a
    # playlist (and a saved slot's Delete row), the album list's All Songs,
    # an album's tracks, Search hits, On-The-Go — judged by what On-The-Go
    # then holds, the banner and the cursor; and a press dropped by MENU or
    # the Hold switch before the hold time (headless/row_hold_test.c). Its
    # disk is the headless disk plus one file the index does not know.
    row_hold_disk = custom_target('row-hold-disk',
      output: ['row_hold_disk.img', 'row_hold_disk.img.ranges'],
      command: [py_hl, files('scripts' / 'make_headless_disk.py'),
                '--vectors', vectors_dir, '--out', '@OUTPUT0@', '--stray'],
      depend_files: files('../../tools/build_index.py',
                          '../../tools/make_config.py',
                          '../../tools/make_log.py',
                          '../../tools/make_otg.py'))
    row_hold_test = executable(
      'row_hold_test',
      sources: ['headless/row_hold_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('row-hold', row_hold_test,
         args: [row_hold_disk[0].full_path(), row_hold_disk[1].full_path()],
         depends: [row_hold_disk],
         timeout: 180,
         suite: 'unit')
    # settings-leave: leaving the Settings root commits the pending change
    # (settings_leave, CFG_COMMIT_SOFT) — a power cut well inside the 3 s
    # debounce keeps it — and, playing with the drive parked, defers it
    # without a spin-up until the platters next turn
    # (headless/settings_leave_test.c).
    settings_leave_test = executable(
      'settings_leave_test',
      sources: ['headless/settings_leave_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('settings-leave', settings_leave_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 180,
         suite: 'unit')
    # resume-context: resume across power cuts brings back the QUEUE — album,
    # Songs, an artist, a genre, Shuffle Songs, a playlist and On-The-Go,
    # Shuffle on — not just the track: same track and second, same queue
    # length and index, the same track on Next (the saved deal), and the
    # main-menu cursor on Now Playing (headless/resume_context_test.c).
    resume_context_test = executable(
      'resume_context_test',
      sources: ['headless/resume_context_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('resume-context', resume_context_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 180,
         suite: 'unit')
    # backlight-dim: run_ui's call site of the idle backlight policy — with
    # Backlight 10 s and Brightness 22 set through Settings, an idle main
    # menu dims to 22/4 just past 10 s, goes out just past 25 s, and a press
    # re-lights at 22, all read off the HAL's backlight events
    # (headless/backlight_dim_test.c).
    backlight_dim_test = executable(
      'backlight_dim_test',
      sources: ['headless/backlight_dim_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('backlight-dim', backlight_dim_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 120,
         suite: 'unit')
    # boot-order: the steps of ui_boot() whose wrong order the device's end
    # state hides — the loading frames in the saved theme with the charger's
    # budget already asked for, the main menu painted once (the gauge primed
    # before the loop seeds it), and a clock mark whose forced write failed
    # re-armed after the boot's cfg_commit_clear(), so the next boot does not
    # act on the same stamp again (headless/boot_order_test.c).
    boot_order_test = executable(
      'boot_order_test',
      sources: ['headless/boot_order_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('boot-order', boot_order_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 180,
         suite: 'unit')
    # az-overlay: the A-Z letter plate on the --library az disk — raised by a
    # fast spin on Songs and Artists ('#', a letter per detent, an empty
    # letter skipped, "The " filed past), held through pauses, gone after
    # the hold with the cursor on the letter's first row; rebuilt when a list
    # of the same length replaces another; never on a 47-row list
    # (headless/az_overlay_test.c).
    az_overlay_test = executable(
      'az_overlay_test',
      sources: ['headless/az_overlay_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('az-overlay', az_overlay_test,
         args: [headless_disk_az[0].full_path(), headless_disk_az[1].full_path()],
         depends: [headless_disk_az],
         timeout: 180,
         suite: 'unit')
    # list-input: the plain list screens' input on rows other than the first
    # (main menu, Music, Artists, Songs, Genres, Queue) on the --library az
    # disk: the wheel clamps at both ends, SELECT opens or plays the row the
    # cursor is on, MENU comes back to the screen beneath with its cursor
    # where it was, and a Queue SELECT jumps playback and returns to Now
    # Playing (headless/list_input_test.c).
    list_input_test = executable(
      'list_input_test',
      sources: ['headless/list_input_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('list-input', list_input_test,
         args: [headless_disk_az[0].full_path(), headless_disk_az[1].full_path()],
         depends: [headless_disk_az],
         timeout: 180,
         suite: 'unit')
    # browse-input: the state the album browser, Playlists, a saved playlist
    # and On-The-Go reset or keep on the --library az disk: the browser's two
    # wheel remainders kept apart across an album, MENU from a Search-opened
    # album back to Search, On-The-Go's entry cursor and free-slot verdict, and
    # the Clear / Delete questions gone after a scroll or a re-entry
    # (headless/browse_input_test.c).
    browse_input_test = executable(
      'browse_input_test',
      sources: ['headless/browse_input_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('browse-input', browse_input_test,
         args: [headless_disk_az[0].full_path(), headless_disk_az[1].full_path()],
         depends: [headless_disk_az],
         timeout: 180,
         suite: 'unit')
    # np-settings-input: the Now Playing wheel (volume, the plate, the Volume
    # Limit, the scrubber's aim, clamps, commit and lapse) and Settings' input
    # (a slider change saved, Brightness driving the backlight, the Date &
    # Time editor's fields, wraps and clamps, MENU writing nothing, the last
    # SELECT writing the RTC and the clock that then runs on the screen)
    # (headless/np_settings_input_test.c).
    np_settings_input_test = executable(
      'np_settings_input_test',
      sources: ['headless/np_settings_input_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('np-settings-input', np_settings_input_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 180,
         suite: 'unit')
    # gestures: run_ui's button gestures (app/gestures.c) judged by the state
    # they leave: RIGHT/LEFT taps and holds, MENU's hold, Now Playing's
    # SELECT and the scrubber, the Hold switch and a press under it, the
    # first touch ending the On-The-Go banner, the wake press, the charging
    # modal's dismissal (headless/gestures_test.c).
    gestures_test = executable(
      'gestures_test',
      sources: ['headless/gestures_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('gestures', gestures_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 180,
         suite: 'unit')
    # suspend: suspend_to_ram() and enter_standby() off the idle path — the
    # PLAY hold under a playing, lit device with changes pending (forced
    # commits, park, white frame, the first frame after the wake), the idle
    # loop's drained-press wake, battery sample and jack watch, the 30-minute
    # and 5 s-hold escalations, and the refused-standby recovery the headless
    # PMU always takes (headless/suspend_test.c).
    suspend_test = executable(
      'suspend_test',
      sources: ['headless/suspend_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('suspend', suspend_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path()],
         depends: [headless_disk],
         timeout: 300,
         suite: 'unit')
    # partial-repaint: the two paths that draw a screen WITHOUT the ordinary
    # full render — list_repaint_partial (a selection move repaints two rows,
    # the header value and the scrollbar; a landed cover repaints its row) and
    # paint_current_screen (the screen behind the Hold banner, and the frame
    # a wake lights) — judged against the full render of the same state, byte
    # for byte. The album list's covers and a header title long enough to
    # reach the "n / m" value come from a variant of the disk (--covers
    # --long-playlist) (headless/partial_repaint_test.c).
    headless_partial_disk = custom_target('headless-partial-disk',
      output: ['headless_partial_disk.img', 'headless_partial_disk.img.ranges'],
      command: [py_hl, files('scripts' / 'make_headless_disk.py'),
                '--vectors', vectors_dir, '--out', '@OUTPUT0@', '--covers',
                '--long-playlist'],
      depend_files: files('../../tools/build_index.py',
                          '../../tools/make_config.py',
                          '../../tools/make_log.py',
                          '../../tools/make_otg.py'))
    partial_repaint_test = executable(
      'partial_repaint_test',
      sources: ['headless/partial_repaint_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('partial-repaint', partial_repaint_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path(),
                headless_partial_disk[0].full_path(),
                headless_partial_disk[1].full_path()],
         depends: [headless_disk, headless_partial_disk],
         timeout: 300,
         suite: 'unit')
    # animations: run_ui's animators while a track PLAYS — the marquee (the
    # Now Playing title, a Songs row), the queue's and the album detail's
    # now-playing bars — every rect they present judged against the full
    # render of that instant, and their pace, scroll rate, dwells and wrap
    # against the code's numbers; the bars stop on pause. Its disk is the
    # stock one plus an album whose one title overflows (--long-title)
    # (headless/animations_test.c).
    headless_anim_disk = custom_target('headless-anim-disk',
      output: ['headless_anim_disk.img', 'headless_anim_disk.img.ranges'],
      command: [py_hl, files('scripts' / 'make_headless_disk.py'),
                '--vectors', vectors_dir, '--out', '@OUTPUT0@', '--long-title'],
      depend_files: files('../../tools/build_index.py',
                          '../../tools/make_config.py',
                          '../../tools/make_log.py',
                          '../../tools/make_otg.py'))
    animations_test = executable(
      'animations_test',
      sources: ['headless/animations_test.c'],
      dependencies: [headless_fw_dep],
      override_options: test_opts,
    )
    test('animations', animations_test,
         args: [headless_anim_disk[0].full_path(),
                headless_anim_disk[1].full_path()],
         depends: [headless_anim_disk],
         timeout: 300,
         suite: 'unit')
    test('firmware-walk', firmware_walk_test,
         args: [headless_disk[0].full_path(), headless_disk[1].full_path(),
                meson.current_build_dir()],
         depends: [headless_disk],
         timeout: 300,
         suite: 'unit')
  endif

  # Fuzz harnesses for every parser that reads the user's disk, plus a
  # replay of their committed corpus and regression inputs as unit tests.
  # tests/fuzz/meson.build explains the two builds.
  subdir('fuzz')
endif
