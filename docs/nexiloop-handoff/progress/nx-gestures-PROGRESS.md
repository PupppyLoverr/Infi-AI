# nx-gestures progress (times PT unless noted)
- Worktree /workspace/nx-gestures/wt (branch nx-gestures), build dir cbuild (Release, tests ON, gtest from /workspace/nx-gestures/gt/prefix).
- Compositor is C++ (Chromium Ash port), not Rust; gesture hooks already exist: input::GestureFilter + wm::WmGestureHandler (3-finger desk swipe + overview swipe), libinput backend forwards swipe/pinch/hold.
- Plan: ScrollInertia (+client policy), 3-finger drag (libinput 3fg), WmGestureHandler rework (3/4-finger swipes, app expose, pinch->Launchpad/show desktop), right-edge 2-finger swipe -> notification centre, settings keys, Settings Trackpad page with animated previews, debug gesture injection for VM tests.
- Note: nx-desktops worker has uncommitted edits to wm_gesture_handler (4-finger accept) + overview_controller; rebase carefully.
