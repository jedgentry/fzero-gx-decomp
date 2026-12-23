# Owner decisions on devices

Why a construct carries a note, or a build flag none, instead of `WARNING: compiler-diff device`. One line per ruling.
`python3 tools/scope_metrics.py` counts every class: `devices`, `stand_ins`, `cri_behaviour` and `lost_code`.

| Ruling | Decision |
|---|---|
| C74, C75 (2026-12-19) | font.c, enemy_ctrl_d.c, cftfx.c: steering whose original form is unknown. Marked `COMPILER STAND-IN`. font.c: replaced by C103. |
| C76 (2026-12-19) | ADX escape compares are `MISSING CRI COMPILER BEHAVIOUR` (docs/CRI_COMPILER.md). `-opt` file flags accepted for gxutil.c and enemy_ctrl_d.c. Later measurement: the enemy_ctrl_d.c flag only serves its stand-in. |
| C77 (2026-12-20) | Unmarked steering and unexplained build overrides are devices. |
| C78 (2026-12-20) | Game RELs are built with GC/2.5. UDP_Stubs is split into its three SDK files. Two sibling asm kernels accepted. |
| C79, C80 (2026-12-20) | `volatile` is original on handles that queued callbacks write, and where retail stores and reloads a word with no call in between. CRI files take the per-file `-inline` setting of the CC0 MK Deception build. |
| C81 (2026-12-20) | dol/av is one GC/2.5 library. camera_c.c is built with `-inline on,noauto`. A one-caller inline counts as original when two games show its construct. OSReset's frame pad is a stand-in for an SDK construct. |
| C82 (2026-12-20) | sfd_mps, mwsfdply, mwsfdsvr, sfx_cnv, sfd_hds and sfd_mpv are built with automatic inlining off. |
| C83 (2026-12-20) | movie_module is built with GC/2.0, except dct_fsri.c (GC/2.5, CRI behaviour). sasnd_core.c and mwsfdcre.c keep their inline settings. |
| C84, C85 (2026-12-20) | A register-allocation pattern alone is not evidence. SndSlotKeyOn and phys.c's inline limit stay devices. |
| C86 (2026-12-20) | cftyp422_ppc.c: deferred generation is CRI's setting; the pragma's position and the two asm converters are stand-ins. |
| C87 (2026-12-20) | FLAG_CLEAR accepted in the three name_entry.c files. effect_car.c's `inline` stays a device. |
| C88 (2026-12-20) | coli.c's FLAG_CLEAR stays a device. Replaced by C102. |
| C89 (2026-12-20) | The end-of-function compares of ADX_DecodeSte4AsMono and AsSte are devices. |
| C90 (2026-12-21) | Review with one test: a construct is not a device when retail has an instruction or load order that only it gives. This clears som.c's stream words and sound.c's `loc_8` (it replaces part of C80). |
| C91 (2026-12-21) | game.c fn_1_2CBAC's one-pass row loop is accepted; it is inferred. memcard.c's `__rlwimi` insert macro stays a stand-in (replaced by C100). From here on, accepted code gets no new note in the source. |
| C92 (2026-12-21) | mpvabdec.c's `always_inline` is accepted. Retail expands the four helpers into a caller that needs about 33 times MWCC's default inline limit, so the original forced it too; which setting it used is unknown. |
| C93 (2026-12-21) | THPDec_draw.c's `SkipAppSegment`, a helper that always returns 0, is accepted. The library's fn_80039E48 also always returns 0 and its caller tests it; retail's frame and registers fit a separate scope. It is inferred. |
| C94 (2026-12-21) | sasnd_ctrl.c is built with `-inline auto,deferred`: four functions hold inlined copies of fn_80064E84 and fn_80064D4C, and plain calls give the same bytes. |
| C95 (2026-12-21) | sasnd_ctrl.c's `SndSlotKeyOn` is accepted as a static function that MWCC inlines under C94. `split` is numbered above a compiler temporary, which a local of the caller cannot be. The function's exact extent is inferred. |
| C96 (2026-12-21) | phys.c's shared object loops are accepted: phys_attr_all, phys_init_all and phys_mode13 have two or three callers. phys_attr_type and phys_test_place have one each and are inferred. |
| C97 (2026-12-21) | sasnd_voice.c is built with `-inline auto,deferred`, as sasnd_ctrl.c (C94): plain calls replace copies of fn_8005DB68, fn_8005FCD8 and fn_8005FBDC, and .sdata2 comes out in retail's order. |
| C98 (2026-12-21) | sfd_tim.c's `sftim_JudgeFrmTime` is accepted: .rodata's constant order needs such a function. The locals that bring sftim_IsGetFrmTime over MWCC's inline limit (517, limit 512) are inferred. |
| C99 (2026-12-21) | sasnd_voice.c reads the articulator state directly; the VoiceEnv accessor is gone. Inferred, not proven: the slot's pan (`SndSlot.unk_8`) is `s8`, and with it the controller value in fn_800643F4 is `u16`. |
| C100 (2026-12-21) | memcard.c fn_1_B4AC0 packs the pad byte with direct `__rlwimi` calls. F-Zero AX's counterpart narrows each insert before the store, which bit-fields do not give. Inferred, not proven: inline asm would look the same. |
| C101 (2026-12-21) | car.c fn_1_8A1B4 measures both distances through one helper that allows for a missing point, as fn_1_210A8 does. Inferred, not proven: retail shows that something folded late there, not what. |
| C102 (2026-12-21) | coli.c fn_1_1D0CC keeps FLAG_CLEAR without a marker, as the name_entry.c files (C87). Inferred, not proven: no second witness for this site. |
| C103 (2026-12-21) | font.c fn_1_4A0D8 holds a compiled-out debug message where no glyph is drawn. Inferred, not proven: retail shows that something folded late there; the text and the switch are invented, and no code links alloc.c's switch names to a test. |
| C104 (2026-12-22) | accessory_b.c's `remap` is accepted: retail's two constants, 1.0504202 and -0.010504202, are the line from full size at distance 4.8 to none at 100. Inferred, not proven: it has one caller. |
| C105 (2026-12-22) | ahx_bits.c and dolphin_trk.c are built with `-inline auto,deferred`, as sasnd_ctrl.c (C94): plain calls replace four copies of fn_800501F4, fn_80050180 and fn_8008D154. Inferred, not proven: the copies match under it too. |
| C106 (2026-12-22) | A local pointer to a local struct in fn_1_144F40 (`row`) and fn_10_1E9CC (`dialog`) is not a device: retail computes the address once and keeps it, which only the pointer gives (C90's test). |
