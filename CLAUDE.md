# Notes for working on GELENKBUSFAHRER

## Working rules (several chats work on these repos at the same time)

- Before you start: list the open PRs (`gh api repos/swtdr34mz-afk/<repo>/pulls?state=open --jq '.[]|[.number,.title]'`).
  If one already covers the same topic, build on its branch instead of opening a second PR.
- Notes go only under `## Unreleased` in CHANGES.md, one point per line (`[minor]` / `[major]` on a line for a bigger
  step, `<!-- no-announce -->` for no Discord post). Never touch VERSION: the release sets it after the merge.
- Shared code (`src/SwtdHelp.h`) belongs in swtdr34mz-afk/swtd-common; don't change one plugin's copy on its own.
- Open the PR when the work is done (a draft while you are still pushing) and stop there: `automerge` merges it once
  the build (Mac included) is green, and the release follows by itself. Don't poll or wait; react only to a red
  build. The label `hold` keeps a PR from merging.
- A change for many repos: try it on one repo first, see it green, then roll it out.
- Save tokens: short outputs (`--jq`, `tail`), no long logs, nothing checked twice.
