# Agent instructions (Sticky Piano Remote)

## Git policy — mandatory, recommendations have priority over efficiency

- **Never run `git push`.** Pushing is done by the human, manually. No
  force-with-lease, no force, no exception. This is also enforced by
  `.githooks/pre-push` (blocks pushes unless the human exports
  `GIT_ALLOW_PUSH=1`); after cloning, run
  `git config core.hooksPath .githooks` to install it.
- Never rewrite history that has been pushed (no rebase/amend/reset of
  commits that exist on the remote). Only unpushed, local commits may be
  rewritten, and only when the user asks.
- Committing locally is allowed — write clean, single-topic commit
  messages; do not commit temp files, generated previews or build output
  unless they are actual deliverables.

## Flashing policy — user data is sacred (played time cannot be re-earned)

- Before ANY flash, back up the practice buckets: flash the device is
  usually safe (NVS lives in its own partition), but
  `~/.platformio/penv/bin/pio run -e sticky -t erase`, a partition-table
  change or a failed flash can destroy it. Run
  `~/.platformio/penv/bin/python tools/backup_practice.py`
  first and keep the file it writes. If the device does not yet run a
  firmware that has `backuppractice`, note that the backup is impossible
  and say so before flashing.
- **Never** run `erase` / `erase_flash`, `wipepractice`, or
  `restorepractice` with anything other than a captured backup — and
  `wipepractice` only on an explicit user instruction.
- If a flash fails or buckets look wrong afterwards, restore from the
  newest backup with the printed `restorepractice …` command, and tell
  the user immediately.

