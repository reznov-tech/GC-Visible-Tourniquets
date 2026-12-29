# Changelog

## Unreleased

### GC Visible Tourniquets performance

- Removed the limp system’s `OnApplyControls` override, periodic gait sampling and both foot bone matrix reads. The controller listens for `LFootDown` and `RFootDown` only while a leg tourniquet is applied.
- Applied a brief slowdown on the affected footfall. Two wrapped legs slow both steps and reduce the base speed limit further. A one-shot release after 150 ms clears the step penalty even if the character stops. Removing the last leg tourniquet cancels the release, removes the listener and clears only the tourniquet restriction. Injury effects remain.
- Skipped footfall speed changes on remote proxies and avoided redundant `SetSpeedLimit` calls when the limit is unchanged.
- Replaced 250 ms fit polling with life-state, stance transition, weapon change and compartment events. Combined repeated equipment notifications into one deferred fit check and skipped model selection for unchanged clothing and pose.
- Hid CAT timestamp digits beyond 16 m and restored them inside 12 m. The band stays attached. Resting CAT straps suspend continuous spring simulation and wake on footsteps. A 500 ms client check still handles camera range and movement without footsteps.
- Updated the US clasp and hanging webbing, Soviet wraps and perforations, and rifle-ready CAT sleeve models. The CAT pull tab now moves independently. Replicated application times update only the matching item.

Workbench testing covered one-leg and two-leg walking, removal and strap sleep and wake. The earlier 20-rifleman benchmark measured an intermediate build. The final event-driven version has no dedicated-server FPS comparison yet.
