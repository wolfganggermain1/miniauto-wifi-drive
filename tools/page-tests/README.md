# Page tests: the phone page in a browser, with a pretend car

These open the real phone page (the HTML inside `robot_wifi/page.h`) in headless
Chromium and press its buttons. A small pretend module (`mock_server.js`) answers
instead of the car. They came out of the review of the Follow line change
([docs/009](../../docs/009-follow-line-and-new-page.md)).

They prove what the page sends and shows. They do not prove anything about a real
phone, a real finger, Safari, or the car.

## Run them

You need Node 18 or newer and [Playwright](https://playwright.dev) with its Chromium
(`npm install playwright`, then `npx playwright install chromium`, in any folder).
If Playwright is not where `node` finds it, point `PLAYWRIGHT` at its folder.

From the repository folder, in two terminals (or put the first in the background):

```
node tools/page-tests/mock_server.js
node tools/page-tests/check.js
```

The full run takes about half an hour and ends with a line like
`624 passed, 0 failed`. Stop the mock afterwards.

| Setting | Does |
|---|---|
| `PORT=8931` | Use another port (give it to both programs). Default 8793. The mock listens on this computer only. |
| `PLAYWRIGHT=/path/to/node_modules/playwright` | Where Playwright is. |
| `ONLY=statics,review2` | Run only some blocks: `statics`, `parity`, `line`, `review2`, `extra`. |
| `ORIGINAL_REF=efedec0` | The parity block compares the page with the one before this change. The mock reads that page from git at this commit (the default is the last commit before the change). `ORIGINAL_PAGE_H=/path/to/page.h` reads it from a file instead. |

## What is here

| File | What it is |
|---|---|
| `mock_server.js` | The pretend module: the page at `/merged`, the page before the change at `/`, every command, the status answer, and switches at `/mock?...` to make it misbehave (lost answers, slow answers, no car, another phone driving, an older module, each reason a Follow line run can end). The list is at the top of the file. |
| `check.js` | The checks. |
| `shots.js` | Takes a picture of each state at eight screen sizes (`node tools/page-tests/shots.js`, mock running). The pictures go to a temp folder, or to `OUT=...`. The four pictures in `docs/images/new-page-*.png` were made this way. |
| `mock_photo.jpg` | A made-up picture the mock hands out as "the photo". |

## What the checks cover

- **parity:** 30 finger actions done on the old page and the new page send the same
  requests in the same order.
- **line:** the Follow line button at seven screen sizes: start, stop, both STOP
  buttons, lost answers, every message, each mode started while the other is on, a
  silent car, and that no element moves or changes size between states.
- **extra** and **review2:** the faults the review found, each with a check that
  fails on the page as it was before the fix. STOP with every kind of request in
  flight (it must be the next request, within 100 ms), touch holds, an older module,
  a module restart, STOP with the car not answering.
- **statics:** two fallbacks for old browsers are in the source.

## Limits, said plainly

- Chromium only. Safari and real phones have not been tried.
- The mock was written from the code and the notes, not from a recording of the real
  module. Where the mock is wrong, the checks are wrong with it.
- The checks are full of fixed waits, so a very slow or very busy computer can fail a
  timing check that is not a fault. Run it again before believing a single failure.
- A held button repeats every 150 ms, so the parity block compares the order of
  different requests, not how many repeats there were.
