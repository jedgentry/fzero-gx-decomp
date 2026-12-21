# Owner decisions on devices

The owner's rulings that change code or build configuration during the device campaign, numbered as in the
campaign's decision log. A ruling here is why a construct carries a plain note (or a build flag carries none)
instead of a `WARNING: compiler-diff device` marker. Anything not covered here stays a device (C77).

- **C74 (2026-12-19).** sel_static_disp.c fn_1_13EA9C reads the pressed bit as F-Zero AX does (accepted as code).
  Plain notes instead of WARNING markers: mpvabdec.c's always-inline helpers, font.c's `x = x`, car.c's
  dead-store pragma, game.c's two dead stores (the pragma stays), and spline.c's weight held as a double.
- **C75 (2026-12-19).** The seven markers left after round 11 become plain notes that call the code a stand-in:
  game.c, memcard.c, enemy_ctrl_d.c, sasnd_voice.c, cftfx.c and sfd_tim.c (two). Each note keeps its measurements.
- **C76 (2026-12-19).** The ADX/CRI markers become `MISSING CRI COMPILER BEHAVIOUR`, counted apart from devices
  (evidence: docs/CRI_COMPILER.md). gxutil.c `-opt nolifetimes` and enemy_ctrl_d.c `-opt nopropagation,nodeadstore`
  are accepted file flags. _prolog_c.c's volatile parameter and rep_memcard.c's accessor become plain notes.
- **C77 (2026-12-20).** Every finding of the mistake pass is a device to fix: unmarked steering, uncounted pragmas,
  per-unit build overrides that differ from their library, ordinary steering labelled as CRI behaviour. sound.c's
  volatile note was never approved and is a device again. Nothing becomes a note without an owner ruling.
- **C78 (2026-12-20).** (1) GC/2.5 is the compiler of the game RELs (configure.py `GAME_REL_COMPILER`); units that
  still need GC/1.3.2 there are devices. (2) movie_module takes one `-inline` set per CRI sub-library (SFD
  `auto,deferred`; MPV/MPS/SFX/CFT/DCT base `auto`); outliers inside a sub-library stay devices. (3) UDP_Stubs is
  split into target_options.c / mslsupp.c / UDP_Stubs.c, the file lists of tp, pikmin2, ac and mkdd.
  (4) adx_bwav.c's WAV_SWAP32 is a REVIEW NOTE (CRI's adx_bau.c has a SWAP32 macro). (5) The RE4 attribution text
  in adx_compiler_diff.h / adx_dcd5.c stays; the result stays a device. (6) fpscr_trunc.h and
  mathutil_vec_sq_distance.h are noted sibling asm kernels, not devices.
- **C79 (2026-12-20).** `volatile` on the heap handles cleared by queued callbacks (run by fn_1_451E4 on the main
  thread) is the original type: sel.c `lbl_10_data_578`, story_mode.c `lbl_7_data_12E74` (retail stores and
  reloads with no call between, which no plain spelling under GC/1.3.2-2.7 gives) and `lbl_1_bss_8B5F4`
  (sel_static.c, used by game.c and sel.c). Checked against other decompilations (SMB1, bfbb and others use the
  same qualifier on callback-written globals). Not covered, still devices: som.c `lbl_1_data_5180/5184`,
  `lbl_1_bss_3B28/3B2C` and sound.c's `loc_8`.
- **C80 (2026-12-20).** The owner took the critic's verdicts on the remaining questions. (1) CRI files whose
  per-file `-inline` value in the CC0 MK Deception build equals ours are CRI build configuration, not devices:
  mpv_vlc.c (`noauto,deferred`), cftfx.c (`auto,deferred`), adx_mgc.c (`noauto,deferred`), alongside mpv_lib.c.
  The same unusual value is needed by two games' builds of the same CRI file. (2) som.c `lbl_1_bss_3B28` is
  `volatile` in the original: retail reads, stores and reloads it with no call in between, which only a qualified
  access gives. `lbl_1_bss_3B2C` (load order only) stays a device. Not decided, still devices: the MK Deception
  `dont_inline` pragmas for the SFD/SFX outliers, FLAG_CLEAR as a macro, winning.c's flag, cftyp422, the OSReset
  pad and gxcache's GC/2.5.
  - Applied in round 16 (crit16 #94; an application of C79/C80, not a new ruling): when som.c's stream state became
    separate objects, two qualifiers moved from view members onto real objects. `lbl_1_bss_3BB8` (the buffer toggle)
    is `volatile` under the C80 class: fn_1_1361C stores it and reloads it with no call between (plain: 112 rows).
    `lbl_1_bss_3BBC` (the ready flag) is `volatile` under the C79 class: the DMA completion callback fn_1_1383C
    writes it. Neither is a new device; `lbl_1_bss_3B2C` and `lbl_1_data_5180/5184` stay devices.
- **C81 (2026-12-20).** Four answers after the round-14 critic. (1) dol/av is one GC/2.5 library: all 17 units link
  retail-exact under GC/2.5 in E, J and P, and the two that discriminate (gxcache.c, PAL gxutil.c) both need it;
  gxcache.c's GC/2.5 is the library's build configuration, and mathutil's slerp takes plain input pointers (SMB1's
  shape). (2) camera_c.c `-inline on,noauto` is the file's original build setting: the CC0 compiler source shows no
  C form keeps its 1-10 statement helpers out of auto inlining, and F-Zero AX's camera editor also calls all eight.
  (3) A one-caller inline whose existence compiled code in two games shows (GX and AX build the same post-call 0/1
  value at the same site) is direct evidence, not a device: camera_b.c `special_course90` is a REVIEW NOTE. Other
  one-caller inlines qualify only with the same two-game proof; sasnd_ctrl.c `SndSlotKeyOn` has none and stays a
  device. (4) OSReset's 16-byte frame pad stands for an unrecovered construct of that SDK revision (ac/sms 16 bytes,
  tww/mkdd/pikmin2/bfbb/mp4 12, sa2b/pikmin gated on the OS build version): it is a stand-in counted with the LOST
  CODE stand-ins, not a device.
- **C82 (2026-12-20).** Answers after the round-15 critic. (1) Six CRI Sofdec files are built with a per-file
  `noauto` value as CRI build configuration, the class of camera_c.c under C81: sfd_mps.c, mwsfdply.c, mwsfdsvr.c,
  sfx_cnv.c, sfd_hds.c and sfd_mpv.c. Retail calls small same-file plain functions that automatic inlining expands
  in every order regime (auto with deferred code generation in the present order, and non-deferred auto with the
  source in retail order), so auto inlining was off for each file; for sfd_mpv this rests on address order, not a
  retail-order compile. mwsfdcre.c stays a device until a retail-order `-inline auto` check: its bytes show only
  that it departs from the library's setting. (2) _prolog.c fn_1_95C's reuse of the arena-size variable for the
  parts base is a REVIEW NOTE: reuse adds no construct, and the function already reuses `i` and `name`. (3)
  OSReset's stand-in comment says plainly that it is counted with the STRIPPED-FUNCTION STAND-IN markers although
  nothing was stripped. (4) Critic verdicts taken: phys.c `phys_reset_objects` (two callers) is accepted;
  `phys_set_object_attrs` (one caller), THPDec_draw.c `SkipAppSegment` and effect_car.c fn_1_6FFA0's `inline` keep
  their code with a WARNING marker; the decompiler-added `const` parameters of movie_module are dropped.
- **C83 (2026-12-20).** Answers after the round-15 follow-up checks. (1) dct_fsri.c's GC/2.5 is a MISSING CRI
  COMPILER BEHAVIOUR note, the C76 class: the back-end log shows GC/2.0 adding a may-alias edge from the store of
  `destination[i]` to the load of `source[i + 1]` once the const parameter pointer is advanced by `addi` in the loop,
  which GC/2.5 and retail do not have; retail's pointers are parameters and the only caller passes two stack arrays,
  so no GC/2.0 source reaches it. (2) sasnd_core.c `-inline on,noauto,deferred` is the unit's build configuration,
  the class of camera_c.c under C81: with the first two functions split off, non-deferred is refuted by the .bss
  layout in E and P, and auto,deferred expands fn_8006A3A4 in P, which retail calls (caveat: E is sasnd 1.13h, P is
  1.30). (3) mwsfdcre.c `-inline noauto,deferred` is CRI build configuration in the same class: in retail order plain
  auto equals noauto but the .bss layout needs deferral, and under deferral auto expands mwsfcre_MallocRfb; only
  noauto,deferred matches in E, P and J. (4) movie_module is built with GC/2.0, MW 2.4.7 build 92: CRI's
  "MW2407 GC05Sep2002Patch3" string points to that line, GC/2.0p1/p2 change scheduling in 11/12 units, and GC/1.3.2
  builds the same units, so the string decides between 1.3.2 and 2.0.
- **C84 (2026-12-20).** Answers after the round-16 critic. (1) Scope of C81: a register-allocation pattern that a
  second game's compiled code reproduces (the value is a compiler temporary, lives in an inline scope, or is kept
  unpropagated), with no construct-specific instruction shape, is not two-game evidence; identical or similar bytes
  show the same source text, not which construct or helper boundary made the allocation. accessory_b.c Check's item
  getter is rejected again, and sasnd_ctrl.c `SndSlotKeyOn`, sasnd_voice.c `SetVolEnvDepth` and rob.c
  `fn_1_92554_mtxA` stay devices. (2) FLAG_CLEAR stays marked at the name_entry bit-30 clears and in coli.c. (3)
  cftyp422_ppc.c's `defer_codegen` stays a device while a lane tries the converters as compiled C with asm statements
  under whole-file deferral. (4) phys.c's `inline_max_size(800)` waits on a check whether F-Zero AX's fn_1_DFBBC also
  expands push_out/push_apart. (5) Critic verdicts taken without a new ruling: adx_dcd5.c's pragma as a file flag
  `-opt nopropagation` is rejected (the pragma and its marker stay); sel.c's shared cursor-step inline is accepted
  (a real second caller); som.c's stream state as separate objects is accepted, with som_probe_1810 as a LOST CODE
  stand-in and the toggle/ready qualifiers under C80/C79; phys.c's marker is corrected, since the limit can also be
  set from the command line (`-pragma inline_max_size(800)` gives the same code).
- **C85 (2026-12-20).** phys.c's `inline_max_size(800)` stays a WARNING device, consistent with C84: F-Zero AX
  shows that push_out/push_apart and phys_move were over the default limit of 512 in both games and were expanded
  anyway, not that a pragma existed; 800 is fitted (every limit from 715 to 820 matches). The AX evidence goes into
  the marker.
- **C86 (2026-12-20).** Answers after the round-17 critic. (1) cftyp422_ppc.c: CRI built the file with deferred
  code generation, as cftfx.c and mpv_lib.c (C80): .bss is the exact reverse of declaration order, and retail's
  converters are compiled C with asm statements that address the tables by a pool base laid out before they were
  generated (round 16, p1). That part of the old marker becomes a build-configuration note. The pragma's mid-file
  start is ours: it exists only because fn_12_3CB74 and fn_12_3D144 are whole-function asm with peephole off, while
  retail compiled them as C with asm statements under the same deferral. It is a stand-in counted with the
  STRIPPED-FUNCTION STAND-IN markers although nothing was stripped (worded like OSReset's under C81/C82), and it
  goes when the converters match as C+asm. docs/ASM_POLICY.md records the two converters as an exception. Devices
  24 -> 23. (2) adx_dcd5.c ADX_DecodeSte4AsMono: the round-17 dead address compares under `opt_dead_assignments
  off`, which replaced three dead asm writes of the parameter addresses, are kept as code but are one WARNING
  device, not MISSING CRI COMPILER BEHAVIOUR: with the escape given from entry (EXP-d21a) the body without them is
  still 86 rows off, and the siblings' end-of-function form is 214, so their position and operand steer the first
  schedule. The change re-spelled a device (asm-only steering to C) and removed none; the count is unchanged.
- **C87 (2026-12-20).** Answers after the round-18 critic. (1) FLAG_CLEAR in the three name_entry.c files (sel,
  option, title): accepted as the file's own form. Every single-bit clear of each file (bits 31, 30, 29, 28) goes
  through the one FLAG_CLEAR macro (measured 0 rows in all three copies), with a REVIEW NOTE per file: retail
  reloads the work pointer between the read and the store of the bit-30 clear, which only the intrinsic gives, and
  F-Zero AX shows the same reload at all three of its copies; the macro text is ours. The three WARNING markers go.
  coli.c fn_1_1D0CC stays a WARNING device, so flag_bit.h's marker stays for coli. (2) effect_car.c fn_1_6FFA0's
  `inline` stays a WARNING: AX shows the function was expanded as an inline candidate, not that `inline` was
  written (an original body of 30 statements or fewer would be expanded too). (3) Critic verdicts taken without a
  new ruling: sasnd_voice.c's SetVolEnvDepth becomes two helpers shared with fn_8005DCEC, a real second caller of
  the same computation (removed); accessory_b.c Check reads its item through the callees' real prototypes, s16
  fn_1_6B48 and f32 fn_1_8CAF4, with the result assigned in the test (removed); phys.c's one-caller
  phys_set_object_attrs is folded into phys_reset_objects, which has two callers (removed); bg_common.c StarterDisp
  names its draw passes with an enum, and the last pass is an enumerator select (removed); THPDec_draw.c
  fn_8003BE1C's unread pad array becomes per-component id/tq arrays (only their frame bytes are evidenced; unmarked
  before, no count change) and fn_8003C1A4's one-caller JpegDecInit gives way to JpegSetupBuffers, the SDK's
  __THPSetupBuffers (REVIEW NOTE). phys.c's E7764Loop1 and E7764Place (with its `f32 k = 5.0f`) were unmarked
  one-caller inlines that fn_1_E7764's bytes need (in place 304 rows; open-coded 20-24; the literal for k 12) and
  are now two WARNING devices, one per construct. Devices 23 -> 18 (four removals, two new markers, three
  name_entry markers gone).
- **C88 (2026-12-20).** Answer after the coli critic (critcoli #110). coli.c fn_1_1D0CC's FLAG_CLEAR stays a
  WARNING device: unlike name_entry.c under C87 there is no second witness, consistent with C84/C87. Lane h19c's
  marker text is taken, and flag_bit.h is corrected: F-Zero AX's counterpart of fn_1_1D0CC is main.dol 80024674,
  which keeps a 0/1 flag there (`li r21,0` under `inside`) and shows nothing about the GX clear; main.dol 800263bc,
  cited before, is fn_1_1C0D0's. The folded forms' gap is one instruction (`li` for retail's `lis; rlwinm`) plus
  branch offsets, not 275 rows of code; the plain `&=` renumbers every register. No count change.
- **C89 (2026-12-20).** Answers after the round-19 critic (crit19 #111-#114). (1) adx_dcd5.c: the EXP-d21a test of
  C76 is applied consistently to the end-of-function dead address compares (with the `opt_dead_assignments off`
  around each function). ADX_DecodeSte4AsMono's compares and ADX_DecodeSte4AsSte's, accepted as MISSING CRI
  COMPILER BEHAVIOUR until then, are one WARNING device each: patched GC/1.3.2 with stack parameters escaped from
  entry closes none of their rows (278 and 227 without them, as under stock GC/1.3.2), and in AsMono they keep the
  argument pointer live through the loop (EXP-h19b). Their parameter copies keep the CRI label. docs/CRI_COMPILER.md
  and the markers say so, and the earlier phrase that the patched compiler left each "one instruction short" is
  corrected. (2) Critic verdicts applied: AsMono's local cursors for the three advanced pointers with the removal of
  `register`, dead_sum with its asm writes and include/adx_compiler_diff.h (h19a; REVIEW NOTE states that only the
  entry block's schedule and colours support the cursors; three removed, the entry compares re-spelled as the end
  compares); rob.c fn_1_92554 reads the wheel translation through the accepted mathutil_mtxA_get_translate_vec
  kernel (h19d; one removed); h19b's and h19c's docs with wording fixes; the C88 flag_bit.h fix. Devices 18 -> 15
  (-3 adx_dcd5, -1 rob, +1 AsSte).
