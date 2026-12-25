# Build prompt for ChatGPT Codex (only with a licensed QNX 6.3 SDK)

Use only if a properly licensed QNX Momentics 6.3.0 SP3 installation is available. Replace the placeholders.

```
Repository: NamelsMissing/cic-apps, branch main. Do not push to other branches and do not trigger workflows.
Goal: build the CIC programs and attach stick ZIPs to a release.
1. QNX Momentics 6.3.0 SP3 is installed at <SDK_PATH> (never copy it into the repository). Set QNX_HOST/QNX_TARGET.
2. python3 tools/build_cic.py --out build/cic
3. python3 tools/stick_build.py --bin build/cic --out build/cicapps-$(cat stick/VERSION).zip --apps all
   python3 tools/stick_build.py --bin build/cic --out build/cicapps-$(cat stick/VERSION)-test.zip --mode probe
4. Run python3 tools/stick_check.py on both ZIPs. Stop on errors.
5. Create release "stick-$(cat stick/VERSION)" with both ZIPs and build/cic/build-info.json.
6. Reply with the release link, SHA-256 and size of the ZIPs, or the complete error log.
Never commit BMW or QNX files, keys or logs.
```
