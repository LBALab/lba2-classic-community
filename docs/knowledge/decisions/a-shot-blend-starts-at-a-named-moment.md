---
type: Decision
title: A blend into or out of a shot starts at a named moment, and is drawn, not simulated
description: The Auto camera blends into and out of a scripted camera shot from two named moments, the zone about to write its shot and the first Auto camera update after one, instead of blending whatever large change it sees at the point the camera is committed, and the blend changes only the view drawn, so the camera's state is what it would be with the setting at 0.
status: draft
generated: { by: claude-code/claude-opus-5-5, at: 2026-10-14T14:00:00Z }
owner: /subsystems/camera.md
sources:
  - id: pr-blend
    resource: https://github.com/LBALab/lba2-classic-community/pull/708
    title: The blend into and out of a scripted shot
  - id: pr-sign
    resource: https://github.com/LBALab/lba2-classic-community/pull/709
    title: A sign's shot shown at once
  - id: pr-prototype
    resource: https://github.com/LBALab/lba2-classic-community/pull/350
    title: The camera-handoff blend prototype, closed
  - id: followcam
    resource: ../../../SOURCES/FOLLOWCAM.CPP
    title: FOLLOWCAM.CPP, the blend's start, its cuts and the view it draws
  - id: object
    resource: ../../../SOURCES/OBJECT.CPP
    title: OBJECT.CPP, where a shot is applied and where a sign applies one
  - id: blend-test
    resource: ../../../tests/automation/test_camzone_blend.sh
    title: The blend fixture
  - id: issue-seam
    resource: https://github.com/LBALab/lba2-classic-community/issues/721
    title: A shot that fires on the walk over a scene seam cuts in
  - id: seam-test
    resource: ../../../tests/automation/test_camzone_seam.sh
    title: The seam fixture
  - id: issue-center
    resource: https://github.com/LBALab/lba2-classic-community/issues/361
    title: Blend the manual Center camera instead of cutting
  - id: center-test
    resource: ../../../tests/automation/test_followcam_center.sh
    title: The Center camera fixture
  - id: issue-sign
    resource: https://github.com/LBALab/lba2-classic-community/issues/729
    title: Separate blend lengths for sign shots and zone shots
  - id: sign-test
    resource: ../../../tests/automation/test_camzone_sign.sh
    title: The sign fixture
---

# Context

A scripted shot writes the whole camera in one frame, and the Auto camera takes it back the same way. On the covered bridge in cube 97 that is 517 units of yaw, 89 of pitch, 250 of distance and 1,700 of look-at point in one frame on the way in, and 2,103 of look-at point on the way out.[^pr-blend] An earlier prototype blended any change above a threshold at the point the camera is committed before the render, with scene changes and cutscenes excepted by name and an eight-frame settle after a scene change.[^pr-prototype] It was closed unmerged as replaced by the camera work merged since, which left two cuts: entering a shot that holds the view, and the look-at point and distance on leaving one.

# Decision

- **Named moments.** A blend starts where a shot is about to take the view (`FollowCamShotTookView`, called from `SetZoneCamera`) and on the first Auto camera update after a shot. Nothing is inferred from the size of a change.[^followcam][^object]
- **Drawn, not simulated.** `FollowCamSetView` sets the camera for the render from the blend while one runs; the globals stay as they would be at 0. With `cam_shot_blend_ms 0`, eleven screenshots were byte-identical to main and the camera trace equal over eight scenarios.[^pr-blend]
- **Never across a cut.** A blend starts only from a view the Auto camera showed with nothing else having had the view since, and every cut ends it at once. A scene change is a cut, with one exception.[^followcam]
- **A seam walked over is not a cut.** What decides is whether the picture goes on, not whether the scene changes. On the walk from one outdoor scene into the next nothing fades and the first frame there shows the same ground, so the view on screen goes over with the hero, moved by the distance between the two scenes' corners, and a blend starts from it or carries on. With the horizon off the same seam fades, and is a cut.[^followcam][^seam-test]
- **What reads the frame waits.** The hidden-hero recentre reads what was drawn, so a view on its way between two others could hide the hero for a reason nobody chose. It and `cam_obstruct`'s reply are held off until the blend ends, and the fixture compares the camera's own trace fields against a run at 0.[^blend-test] What the blend does about a hero its own way would hide is drawn only as well: a rise in the pitch that is nothing at both ends, `FollowCamBlendRiseStep`.[^followcam]

Center camera is a third named moment, behind a setting of its own (`cam_center_blend_ms`, 0 as shipped, which is the cut).[^issue-center] It is a press, so the player waits for the view, and a length that suits a shot does not suit it. The blend is the same one: it starts from the view on screen on the first update after the press, and changes only the view drawn.[^followcam][^center-test] The recentres nobody pressed a key for (the hidden-hero recentre, a script's camera order) stay cuts.

A blend toward a view that cannot keep moving is wrong, and the first exception arrived after merge: a sign that names a shot draws one frame and holds it under the message, so a blend in showed its first instant, the old view, for the whole message. That shot is applied whole (`FollowCamShotAtOnce`, after `SetZoneCamera` in `GereZoneMessage`), and closing the message still blends back.[^pr-sign][^object]

That way back can have a length of its own (`cam_sign_blend_ms`, 0 as shipped, which is the shots' length).[^issue-sign] In a play test the covered bridge, walked through, was best at about 1600 ms, and a sign, whose reader waits for the view to come back, at 600. Which of the two a shot is comes from the moment again and not from the zone, since a sign can name a zone that holds the view by itself: a blend that starts by the update of the step after a sign's is the sign's.[^followcam][^sign-test]

The seam was at first a cut like every other scene change. A shot whose box lies over the edge then cut in on the first step of the next scene, with nothing between the two pictures to hide it: 138 degrees in one frame on the walk from cube 42 into 43, with latching shots shown.[^issue-seam][^seam-test]

# Non-goals

- **Smoothing a cutscene, any other scene change or a recentre the player did not ask for.** They are cuts on purpose.
- **Holding a sign's text back until its shot is reached.** It would delay every sign by the blend. The message draws the glide behind itself instead (`cam_text_glide`, on by default), and so does one that opens while any other blend runs.
- **Changing what a shot does to the camera's state.** That is `cam_zone_return`'s, and the blend is measured to leave it alone.

[^pr-blend]: Pull request 708 on origin, the before and after on the covered bridge and the byte-identical check at 0.
[^pr-sign]: Pull request 709 on origin.
[^pr-prototype]: Pull request 350 on origin, closed unmerged.
[^followcam]: [SOURCES/FOLLOWCAM.CPP](../../../SOURCES/FOLLOWCAM.CPP), `FollowCamShotTookView`, `FollowCamSetView`, `FollowCamShotAtOnce`, `FollowCamWalkIntoScene`, `FollowCamSyncTarget` and `FollowCamForgetLoan`.
[^object]: [SOURCES/OBJECT.CPP](../../../SOURCES/OBJECT.CPP), `SetZoneCamera` and `GereZoneMessage`.
[^blend-test]: [tests/automation/test_camzone_blend.sh](../../../tests/automation/test_camzone_blend.sh), the comparison against the run at 0.
[^issue-seam]: Issue 721 on origin.
[^seam-test]: [tests/automation/test_camzone_seam.sh](../../../tests/automation/test_camzone_seam.sh), the header comment and the runs with the setting at 0.
[^issue-center]: Issue 361 on origin, and its comment of 2026-10-18 that lists what the blend left to do.
[^center-test]: [tests/automation/test_followcam_center.sh](../../../tests/automation/test_followcam_center.sh), the length, the ends and the comparison against the run at 0.
[^issue-sign]: Issue 729 on origin, the play test's lengths.
[^sign-test]: [tests/automation/test_camzone_sign.sh](../../../tests/automation/test_camzone_sign.sh), a sign and the covered bridge in one walk, at two lengths.
