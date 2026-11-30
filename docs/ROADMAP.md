# ZyZGfx Evolution — Roadmap

Target throughout: **GTA San Andreas Android 2.10, AML, ARM64**, phone-only
development (Xiaomi 11 Lite 5G NE), mode **Ultra Realistic + Balanced
Performance**.

Rules for every stage:

- One stage at a time. Test loading in GTA SA 2.10 after each stage.
- Never modify or replace original game files.
- Never replace the original `libZyZGfx64.so`.
- Test 0.1 applies no effects regardless of `zyzgfx.ini` values —
  effect values are intended settings for their stage, read/logged
  only until that stage implements them.
- If a stage crashes the game, that stage is the first suspect — roll it
  back before adding anything else.

---

## Stage 0 — Test 0.1: safe load check  ← current stage

- Plugin loads through AML in GTA SA 2.10 without a crash.
- Logs a startup message to logcat (tag `ZyZGfx`).
- Reads `zyzgfx.ini` and logs the values.
- Logs a basic environment / game-version note (full version check once
  the AML Plugin SDK is wired in — see TODOs in `src/main.cpp`).
- **No rendering changes. No effects. No game-file changes.**

Exit criteria: startup log appears, game runs normally, no crash.

## Stage 1 — Color Grading and Tonemapping

- First visual change, deliberately the cheapest and safest.
- Config: `[Post]` — `Exposure`, `Saturation`, `Contrast`, `Sharpen`.
- Exit criteria: visible colour improvement, no crash, no major FPS loss.

## Stage 2 — Bloom and Sharpen

- Config: `[Bloom]` (`Intensity`, `Threshold`), `[Post] Sharpen`.
- Keep both subtle; heavy bloom is a common FPS and stability problem.
- Exit criteria: stable load + acceptable performance on the test phone.

## Stage 3 — Ambient Occlusion (AO)

- Config: `[AO]` (`Strength`, `Radius`).
- AO is expensive on mobile GPUs — introduce with a low-cost setting
  first and measure before raising quality.
- Exit criteria: stable, with FPS still in the balanced target range.

## Stage 4 — Improved lighting and shadows

- Config: `[Lighting] Strength`.
- Lighting/shadow quality improvements, in small sub-steps.
- Shadow changes are high-risk for crashes and artefacts — test each
  sub-step separately.
- Exit criteria: stable across different in-game times of day/weather.

## Stage 5 — Water and reflections

- Config: `[Reflections]` (`Enabled` — stays `false` until this stage —
  `Strength`).
- Water effects and reflections (including any screen-space reflection
  work — SSR was explicitly excluded from Test 0.1 and belongs here).
- Exit criteria: stable near water/reflection-heavy areas, no artefacts
  severe enough to break the Ultra Realistic goal.

## Stage 6 — Performance tuning toward 60 FPS

- Profile on the Xiaomi 11 Lite 5G NE, which is the reference device.
- Tune effect quality/resolution scales to hold the Ultra Realistic +
  Balanced target as close to 60 FPS as the device allows.
- Be honest about the result: report the measured FPS, not the target,
  if the target is not reached.

---

## Before Stage 1 can start (open blockers)

- [ ] **Build path (decided): `ndk-build` only** — `Android.mk` +
      `Application.mk` → `libZyZGfxEvolution.so` (arm64-v8a,
      android-21, C++17). `CMakeLists.txt` is kept as an alternative
      skeleton only, not the chosen AML build path.
- [ ] **Cloud build:** create a GitHub repo from this project and push
      — `.github/workflows/build.yml` installs SDK tools + NDK
      27.2.12479018, clones the AML Plugin SDK into
      `third_party/aml-psdk/`, runs `ndk-build`, verifies the .so with
      `llvm-readelf`, and uploads artifact
      `ZyZGfxEvolution-Test-0.1-ARM64`. No phone installs needed.
      **Not done yet: no repo, no workflow run, no .so.**
- [ ] **Unification TODO (first build):** match `src/main.cpp`'s AML
      SDK entry point and config loading against the real AML SDK
      headers; unify `main.cpp` with the standalone parser in
      `src/config.cpp`; verify the proposed INI path
      `/sdcard/AMLMods/GTASA/ZyZGfxEvolution/zyZgfx.ini`
      (an example to verify, not a confirmed convention). ChatGPT
      proposed an `ON_MOD_LOAD`-based entry following the official
      AML example — a lead to verify against the real SDK, **not**
      an established fact; `main.cpp` keeps its `TODO(AML SDK)`
      placeholders until then.
- [ ] **The three checks:** (1) Compile against the real SDK,
      (2) Link — an AArch64 `libZyZGfxEvolution.so` is produced,
      (3) Runtime — AML loads it in GTA SA 2.10 without a crash and
      the startup log appears. None has passed yet.
- [ ] Test 0.1 built, loaded via AML, and confirmed via logcat.
