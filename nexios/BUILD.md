# Build instructions

## Environment used in this run

- OS: Ubuntu Linux x86_64
- Node: v20.20.2
- pnpm: 9.15.9
- RAM: 31 GiB
- Free disk at session start: 98 GiB on `/home/ubuntu`

## NexiOS prototype

Install dependencies:

```bash
pnpm install
```

Run interactively:

```bash
pnpm dev:nexios
```

Build static web artifact:

```bash
pnpm build:nexios
```

Output:

```text
apps/nexios/dist/index.html
apps/nexios/dist/assets/*.js
apps/nexios/dist/assets/*.css
apps/nexios/dist/assets/*.woff2
```

Serve the production build:

```bash
pnpm --filter @nexios/system-prototype preview
# http://127.0.0.1:4174/
```

Capture screenshots (with preview server running):

```bash
pnpm shots:nexios
```

Outputs are written to `artifacts/nexios/*.png`.


## NexiOS Android runtime prototype

The Android artifact requires JDK 17+, Android SDK platform 36, Android Build Tools 36, platform-tools, and the Android emulator. In this run the SDK was installed at `/home/ubuntu/android-sdk`.

```bash
export ANDROID_HOME=$HOME/android-sdk
pnpm build:nexios-android
```

Equivalent direct command:

```bash
cd apps/nexios-android
./gradlew testDebugUnitTest lintDebug assembleDebug
```

Output:

```text
apps/nexios-android/app/build/outputs/apk/debug/app-debug.apk
```

Final debug APK in this run:

- size: 948,007 bytes
- SHA256: recorded beside the copied artifact in `artifacts/nexios-android/nexios-shell-debug.apk.sha256`
- signing: Android debug key; not a release or production artifact

### Emulator setup used

```bash
sdkmanager   "platform-tools" "emulator"   "platforms;android-36" "build-tools;36.0.0"   "system-images;android-36;google_apis;x86_64"
avdmanager create avd -n NexiPhone -k "system-images;android-36;google_apis;x86_64" --device pixel_6
avdmanager create avd -n NexiTablet -k "system-images;android-36;google_apis;x86_64" --device pixel_c
```

The AVD data partition was increased to 4 GiB. Android 36.1 emulator images crashed repeatedly in SurfaceFlinger readback during screenshot capture in this environment, so verification used the stable Android 36 x86_64 Google APIs image.

Helper:

```bash
scripts/nexios-android-emulator.sh NexiPhone
```

The script waits for Android boot completion, unlocks the emulator, installs the debug APK, and launches the shell. Runtime smoke commands are documented in `TESTING.md`.

## Full workspace commands

```bash
pnpm typecheck
pnpm lint
pnpm test:unit
pnpm build
```

The pre-existing Vellum workspace may require the Electron binary for its own e2e/dev workflow. See `docs/vellum-README.md`.

## Why no AOSP image was built

AOSP documents the following current requirements for building the latest release branch:

- 64-bit x86 system
- at least 400 GB free disk space (250 GB checkout + 150 GB build)
- minimum 64 GB RAM
- 64-bit Linux with suitable glibc; Ubuntu 18.04+ packages

This VM is x86_64 Linux but has only 31 GiB RAM and had 98 GiB free disk. It therefore fails both hard requirements before source download. Attempting a full checkout/build would not be a credible use of the run and would likely fail mid-way.

## Reproducible path to a real OS image

Once a suitable workstation or CI runner is available:

```bash
mkdir nexios-aosp
cd nexios-aosp
repo init --partial-clone --no-use-superproject \
  -b android-latest-release \
  -u https://android.googlesource.com/platform/manifest
repo sync -c -j"$(nproc)"
source build/envsetup.sh
lunch aosp_cf_x86_64_only_phone-aosp_current-userdebug
m
```

Target selection must be revalidated at that time. Physical-device builds additionally require a maintained device tree, kernel source, vendor components, bootloader/recovery plan, signing decisions, and explicit authorisation before flashing.
