# Review working papers

These are the papers from the code review of 5 December 2026, as the reviewers wrote
them. The short version is in [008 Review record](../008-review-record.md). Read that
first; come here when you want to know exactly why a line of code is the way it is.

| File | What it is |
|---|---|
| [round1-1-finders.md](round1-1-finders.md) | Round 1: all 90 points raised, numbered 1 to 90. |
| [round1-2-adversary.md](round1-2-adversary.md) | Round 1: the attempt to disprove each point. |
| [round1-3-referee.md](round1-3-referee.md) | Round 1: the ruling. 70 real, 1 critical. |
| [round1-4-fixes.md](round1-4-fixes.md) | What was changed after round 1, point by point. |
| [round2-1-finders.md](round2-1-finders.md) | Round 2: 35 points, numbered R1 to R35. |
| [round2-2-adversary-and-fixes.md](round2-2-adversary-and-fixes.md) | Round 2: the adversary's verdicts and what was changed. |
| [round3-changes.md](round3-changes.md) | What was changed after the round-2 referee said "not yet". |
| [gripper-twitch-fix.md](gripper-twitch-fix.md) | The separate short review of the gripper fix. |

Things to know when reading them:

- They are working papers, not polished documents. Line numbers refer to the code
  as it was at that moment, not as it is now.
- Inside the papers the files have their old names: `merged_finder_report.md` is
  now `round1-1-finders.md`, `adversary_report.md` is `round1-2-adversary.md`,
  `referee_report.md` is `round1-3-referee.md`, `round1_fix_log.md` is
  `round1-4-fixes.md`, and `round2_merged.md` is `round2-1-finders.md`. The single
  finders' own reports and the frozen copy of the code they mention are not kept here.
- "ino" means `robot_wifi/robot_wifi.ino`, "page" means `robot_wifi/page.h`, "car"
  means `car_control/car_control.ino`.
- The round-2 and round-3 referee rulings were given in the working session and
  were not saved as files. Their outcome is in the review record: round 2 "not yet"
  (two medium points), round 3 "pass".
- "skool review" is the name of the three-part review method.
