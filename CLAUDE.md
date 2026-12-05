# Notes for an AI assistant working on this project

This is a real robot car that children use. Read [CONTRIBUTING.md](CONTRIBUTING.md)
before changing anything: its rules are not optional.

The ones that matter most:

- Never remove a feature. Add on top. Ask the owner before taking anything away.
- Back up each file before editing it: `name.bak-YYYYMMDD-tag`.
- Do not change the items listed under "Do not change these" in CONTRIBUTING.md
  without a new review and new tests on the car.
- No code goes onto the car until it has passed a review (docs/008-review-record.md).
- Uploads only with the car's battery off, and only after asking the person at the
  car. If an upload fails, say clearly that the car must not drive.
- Only one session may hold a board's USB port. Ask before you take it.
- Never print, copy or commit the Wi-Fi password. It lives in
  `robot_wifi/wifi_settings.h`, which git ignores.
- You cannot see the car. Ask what it did; do not assume.
- During hands-on work give short instructions in plain words: the next step only.
- Report honestly: say what was checked and what was not.

Where things are:

- How everything talks to everything: docs/004-how-it-works.md
- How to build and upload, with the known traps: docs/003-build-and-flash.md
- What has been checked on the real car and what has not: docs/005-safety-and-testing.md
- What is next: docs/007-roadmap.md
