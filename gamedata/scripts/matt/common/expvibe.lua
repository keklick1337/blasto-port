-- Script expvibe (GLOBAL) of the item COMMON in MATT.
-- The ground shakes after a nuke: four pushes of the camera, 5 frames apart.
-- s[-1]: strength for the motors of the gamepad.
script("expvibe", "GLOBAL", function(self, s)
    s:reserve(1)
    game.shake_camera(100)
    s:wait(5)
    game.shake_camera(150)
    s:wait(5)
    game.shake_camera(200)
    game.set_rumble(s[-1])
    s:wait(5)
    game.shake_camera(150)
end)
