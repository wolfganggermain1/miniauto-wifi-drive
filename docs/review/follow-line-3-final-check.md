# Follow line and the new page: the final independent check

6 December 2026. After round 2 a separate check read the round-2 fixes once more,
looking only for side effects. It found **3 low** points. All three were fixed. They
are tagged `review 3 fix F1` to `F3` in the code.

| # | Side effect found | Fix |
|---|---|---|
| F1 | **Flicker at a table edge.** After R2, "all four dark" counted as "line seen". A sensor right at its threshold (over an edge, say) flickering between all dark and nothing would never reach 0.3 s of unbroken dark, and never reach 1 s of "lost" either. The car could creep on. | All four dark no longer counts as "seen". Unbroken dark still ends after 0.3 s as "end of the line". Flickering dark ends as "line lost" within about a second. A crossing still passes: it has the line before and after it. |
| F2 | **"Braking" not shown.** With the avoid brake on and something in front, the hold set the speed to 0, so the brake no longer counted the car as going forward and switched itself off again. | While a following car is held, the brake counts it as going forward. "Braking" stays on steadily, with one beep. Not during the 3-second start check. Other modes are unchanged. |
| F3 | **A light or trim change lost at STOP.** After R3, a light or trim change cut short by a STOP was dropped, but the page already showed the new value. | Only a gripper step is dropped. A light or trim change goes out once more, after the STOP, so the car ends up with what the page shows. It never delays the STOP. |

## Tests after the fixes

Car program: **114 checks, all passed** (the round-2 code fails the 4 new F1 and F2
checks). Module host test: **33, all passed**. Page: **624, all passed**. Both
programs build.

## Ruling

Nothing critical or medium open. One point left for the bench (A20, the 0.3 s
all-dark time). **Passed for a bench trial. Not loaded, not tried on the car.**
