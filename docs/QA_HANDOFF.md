# QA handoff for Claude

## Refresh without compiling

From the checkout, run the following commands. The last argument is a disposable report directory. Eight generated files there are replaced on each run. Keep human annotations elsewhere.

```sh
python3 tools/test_evidence.py
python3 tools/evidence.py . build/qa-report
```

The scanner only reads Git metadata, documentation, test text, configuration files and existing CTest logs. Keep its output local. It includes excerpts from the working copy. It never updates the conversion ledger. Each row ID follows series, change text and kind through changes to the state column. Reconcile renamed rows explicitly. The tool refuses duplicate IDs and unexpected column counts. A renamed table header can omit a series, so compare series totals after documentation edits.

## Evidence and triage

- STATUS.md summarizes author claims and saved runs. The commit identifies the checkout at scan time. Existing logs cannot establish which revision was tested. Cache flags describe the current build folder.
- changes.tsv contains the full feature inventory. queue.tsv selects planned, open, deferred, explicitly unbuilt, unchanged and untestable entries. Inspect other entries separately. A documented change can encompass multiple settings.
- registry.tsv compares documentation and selectable names. Counts show test sources that mention each ID and how many of their names passed in each saved log. One test can mention multiple IDs, including in comments. These are not counts of covered features. pending.tsv records changes in classification between HEAD and the working tree. Changes in wording within a classification are outside this comparison.
- review.tsv is a list of test comments mentioning code review. Triage each as covered elsewhere, automation possible, manual observation required, or obsolete. A text match alone proves none of these.
- runs.tsv lists individual outcomes. snapshot.json includes the document checksum and names missing from each log. Platform exclusions and filtered runs both cause missing names. Consult tests/CMakeLists.txt before calling any omission a failure.
- Keep an independent evidence record per claim using the template in this folder. Use a fresh row per observation. Record exact revision, local changes or patch digest, configuration, check name, result and artifact. Never infer a pass from a source comment. Retain failed observations when a later run passes.
- During iteration, select affected tests and record that the run was partial. Before release require full results for each supported configuration on a clean pinned revision. Archive logs immediately outside CTest's replaceable LastTest.log. Use distinct run directories. Confirm free space before rebuilding. Never prune another session's build tree.

## Release checklist

- [ ] Name the release owner, supported platforms, exact compiler versions and dependency sources. Reproduce from a clean checkout on a second machine.
- [ ] Inventory third-party components, licenses and redistribution permissions. Obtain review of uncertain provenance before selecting a license or publishing.
- [ ] Inspect the proposed distribution and Git history for private paths, personal data, original game files, generated analysis and build artifacts. Keep local evidence private.
- [ ] Publish contributor instructions and a regression report template covering build ID, configuration, minimal input, expected and actual result and reproducibility. Redact personal data.
- [ ] List unsupported cases, test exclusions, persistence limitations and outstanding manual reviews. Test backups and restoration on disposable copies.
- [ ] Archive the exact revision, test matrix, artifact hashes and known issues. Owner approval precedes external release.

## Inventory checks

The saved-run table describes each log at the time it was written. Complete refers to result coverage within that log, including failures and skips. Read the current inventory separately. Before attributing a result to a release, check the exact revision and input digest. Neither file presence nor timestamps prove a build is current.

The inventory supports the current CMake bracket-quoted add_test format, with Windows exclusions for build-win32. It checks registered file names and nonzero sizes without executing binaries. A missing or unsupported manifest produces unknown values. The JSON inventory lists absent binaries, unregistered sources, obsolete registrations, unmatched outputs, missing results and unexpected results. The SHA-256 identifies the raw saved log. Files with later timestamps are counted under src and tests only. A zero count cannot rule out changes.
