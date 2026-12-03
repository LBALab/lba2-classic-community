# Security policy

## Reporting a vulnerability

Please don't open a public issue for a security problem. Report it
privately through GitHub: open the **Security** tab of this repository
and choose **Report a vulnerability**. Only the maintainers can see the
report.

Include what you can: the version or commit, your platform, the steps or
the file that triggers it, and what happens. A crafted save, data or
config file that reproduces it helps most.

This is a volunteer project, so there is no fixed response time. We will
acknowledge the report, keep you posted, and credit you in the advisory
unless you'd rather not be named.

## Supported versions

Fixes go into `main` and the next release. Older releases are not
patched.

## Scope

In scope:

- Memory-safety bugs (buffer overflows, out-of-bounds reads or writes,
  use-after-free) that a crafted save file, game data file, config file
  or input recording can trigger.
- Problems in the release packages or the workflows that build them.

Out of scope, please file these as normal issues:

- Crashes on unmodified original game data.
- Gameplay bugs, cheats and the developer console.
- Bugs in the original retail game.
- Problems in third-party libraries such as SDL. Report those upstream,
  and tell us if a release ships an affected version.
