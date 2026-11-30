# ZyZGfx Evolution — Test 0.1

A graphics mod / plugin project for **GTA San Andreas Android**.

> **Status: Stage 1 + Group A built and delivered for device testing.** Color Grading + ACES Tonemapping, Bloom and Sharpen are built into `libZyZGfxEvolution.so` (ARM64, AML). Stage 1 was tested on-device: the game runs with no crash, AML loads the mod, and the filter is visible. A separate log-only RenderWare camera probe (`libZyZGfxRWProbe.so`) is built for the deep AO / lighting / reflections work. Real AO, lighting and reflections are not done yet — they need scene depth via RenderWare integration.

## Target

| Item | Value |
|---|---|
| Game | GTA San Andreas Android **2.10** (64-bit) |
| Mod loader | **AML** (Android Mod Loader) |
| Architecture | **ARM64** (`arm64-v8a`) |
| Language / standard | C++17 |
| Development device | Xiaomi 11 Lite 5G NE (phone-only development) |
| Intended mode (later stages) | Ultra Realistic + Balanced Performance |

## What Test 0.1 is — and is not

Test 0.1 is a **safe load check only**. Its entire job is to answer one
question: *does AML load this plugin in GTA SA 2.10 without a crash?*

It does:

- Start up when loaded.
- Log a startup message to Android logcat (tag: `ZyZGfx`).
- Read values from `config/zyzgfx.ini` with the standalone INI reader
  in `src/config.cpp` (standard library only — see below).
- Log the values it read and a basic environment/version note.

It does **not**:

- Change lighting, shadows, colours, water, or any other rendering.
- Add Bloom, Ambient Occlusion, SSR, sharpening, or any other effect.
- Modify, patch, or replace any original game files.
- Replace the original `libZyZGfx64.so` — do not overwrite that file
  with anything built from this project.

Effects are added gradually, one stage at a time, only after Test 0.1
loads cleanly. See [`docs/ROADMAP.md`](docs/ROADMAP.md).

## Project structure

```
ZyZGfxEvolution/
├── README.md              <- this file
├── Android.mk             <- CHOSEN build path: ndk-build (see below)
├── Application.mk         <- ndk-build settings: arm64-v8a, android-21
├── CMakeLists.txt         <- alternative skeleton, NOT the chosen path
├── .github/workflows/
│   └── build.yml          <- cloud build (GitHub Actions + NDK)
├── src/
│   ├── main.cpp           <- trial plugin skeleton (C++17)
│   ├── config.h           <- config types/defaults (standalone)
│   └── config.cpp         <- standalone INI reader (stdlib only)
├── config/
│   └── zyzgfx.ini         <- sectioned config matching src/config.cpp;
│                             Test 0.1 only reads/logs it, applies nothing
├── docs/
│   └── ROADMAP.md         <- staged plan after Test 0.1
├── third_party/
│   └── README.md          <- placeholder: AML SDK is cloned here by
│                             the cloud build as third_party/aml-psdk/
├── sdk/
│   └── README.md          <- older placeholder for the AML Plugin SDK
├── shaders/
│   └── README.md          <- placeholder: no shaders in Test 0.1
└── build/
    └── README.md          <- placeholder: build output goes here
                             (ndk-build: build/libs/arm64-v8a/)
```

## Build notes — read this before expecting a `.so`

This is honest about what is known and what is not yet verified:

- **Build path decided: `ndk-build` only** (`Android.mk` +
  `Application.mk`), producing `libZyZGfxEvolution.so` for
  `arm64-v8a`, platform `android-21`, C++17. The existing
  `CMakeLists.txt` is kept as an **alternative skeleton only — it is
  not the chosen path** for the AML build.
- **Chosen route: cloud build, no phone installs needed.** Create a
  GitHub repository from this project, push the files, and
  `.github/workflows/build.yml` ("ZyZGfx Evolution ARM64 Build") runs
  on GitHub Actions (`ubuntu-24.04`): it installs the Android SDK
  tools + NDK `27.2.12479018`, clones the official AML Plugin SDK
  (`https://github.com/AndroidModLoader/aml-psdk.git`) into
  `third_party/aml-psdk/`, runs `ndk-build`, verifies the output with
  `llvm-readelf`, and uploads the artifact
  `ZyZGfxEvolution-Test-0.1-ARM64` (kept 14 days) to download.
  The cloud build has run and succeeded several times (GitHub Actions, NDK 27.2.12479018, aml-psdk pinned to commit 6dd5c931). The repo exists at github.com/ninja99999-dev/ZyZGfxEvolution and the built `.so` files are delivered from the Actions artifacts.
- Building an AML plugin requires the **official AML Plugin SDK**
  (headers + entry-point conventions) and an Android NDK toolchain
  targeting ARM64 with C++17. The SDK is **not** vendored in this
  package — the cloud build clones it into `third_party/aml-psdk/`,
  and `src/main.cpp` still contains clearly labelled `TODO`
  placeholders where the real SDK headers and calls must be wired in.
  The AML include paths in `Android.mk` are the **expected layout
  from the Test 0.1 design, to be verified on the first build**.
- **Unification TODO (first build):** `src/main.cpp`'s AML SDK entry
  point and its config loading must be matched against the **real**
  AML SDK headers. `src/config.cpp` is a complete standalone parser,
  but `main.cpp` still uses its own minimal starter reader and
  placeholder config path; the two must be unified then. The proposed
  on-device INI path
  `/sdcard/AMLMods/GTASA/ZyZGfxEvolution/zyZgfx.ini`
  is an **example to verify**, not a confirmed AML convention.
- **ChatGPT design note:** in the design conversation, ChatGPT
  proposed an `ON_MOD_LOAD`-based entry point following the official
  AML example. That proposal is recorded here as a lead only — it has
  **not** been verified against the real SDK, which is why
  `src/main.cpp` keeps its honest `TODO(AML SDK)` placeholders.
- **AndroidIDE has no official direct support for installing the
  Android NDK.** AndroidIDE can be used to edit and organise the
  project, but it is not guaranteed on its own to build an AML plugin.
  The cloud-build path above avoids needing it (or Termux) at all.
- No build has been attempted from this project yet, and nothing here
  has been run inside GTA SA. Treat every step after "edit the code"
  as **to be verified**.

### The three checks Test 0.1 must pass

1. **Compile** — the sources compile against the real AML SDK headers.
2. **Link** — `ndk-build` produces an AArch64
   `build/libs/arm64-v8a/libZyZGfxEvolution.so` (checked with
   `llvm-readelf` in the workflow).
3. **Runtime** — AML loads the plugin in GTA SA 2.10 without a crash,
   and the Test 0.1 startup message appears in logcat (tag `ZyZGfx`).

Checks 1 and 2 have passed (compiles against the real AML SDK headers; ndk-build produces an AArch64 `libZyZGfxEvolution.so`). Check 3 has passed for load: AML loads the plugin in GTA SA 2.10 without a crash and the Test 0.1 startup message appears in logcat (tag `ZyZGfx`).

### Intended build flow (cloud — once the repo exists)

1. Create a GitHub repo from this project and push to `main`/`master`
   (or trigger the workflow manually with `workflow_dispatch`).
2. GitHub Actions installs SDK/NDK, clones the AML Plugin SDK into
   `third_party/aml-psdk/`, and runs `ndk-build`
   (`APP_BUILD_SCRIPT=Android.mk`, `NDK_APPLICATION_MK=Application.mk`,
   output to `build/libs/`).
3. Fix whatever the first build exposes: real SDK include layout,
   the SDK entry point in `src/main.cpp`, and unifying `main.cpp`
   with `src/config.cpp` + the verified INI path. (`src/config.cpp`
  itself is SDK-independent and has been host-compiled and
  parser-tested with a C++17 compiler — that is a host check only,
  not an Android/NDK build.)
4. Download the `ZyZGfxEvolution-Test-0.1-ARM64` artifact.
5. Install/load it through AML **alongside** — never replacing —
   original game files, and check logcat (tag `ZyZGfx`) for the
   Test 0.1 startup message.
6. Only if it loads without a crash: move to Roadmap Stage 1.

## Safety rules for this project

1. Never modify or replace original game files.
2. Never replace the original `libZyZGfx64.so`.
3. One effect/stage at a time; test after each stage.
4. If it crashes, the last stage added is the first suspect.
5. Test 0.1 applies no effects regardless of config values — the
   Bloom/AO/lighting values in `zyzgfx.ini` are intended settings for
   later stages, read and logged only. Reflections stay disabled
   until a renderer exists.
