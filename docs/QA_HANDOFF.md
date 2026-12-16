# QA handoff for Claude

## Refresh without compiling

From the checkout, run the following commands. The last argument is a disposable report directory. Six generated files there are replaced on each run. Keep human annotations elsewhere.

```sh
python3 tools/test_evidence.py
python3 tools/evidence.py . build/qa-report
```

The scanner only reads Git metadata, documentation, test text, configuration files and existing CTest logs. Keep its output local. It includes excerpts from the working copy. It never updates the conversion ledger. Each row ID follows series, change text and kind through changes to the state column. Reconcile renamed rows explicitly. The tool refuses duplicate IDs and unexpected column counts. A renamed table header can omit a series, so compare series totals after documentation edits.

## Evidence and triage

- STATUS.md summarizes author claims and saved runs. The commit identifies the checkout at scan time. Existing logs cannot establish which revision was tested. Cache flags describe the current build folder.
- changes.tsv contains the full feature inventory. queue.tsv selects planned, open and deferred entries. Inspect other entries separately. A documented change can encompass multiple settings.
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
