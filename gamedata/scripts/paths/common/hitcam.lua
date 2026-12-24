-- Script hitcam (OBJ) of the item COMMON in PATHS.
-- The camera object camobj was hit: for 15 seconds the picture is seen from it, then it can be hit again.
-- s[-1]: who hit it, then the mode the camera had before.
script("hitcam", "OBJ", function(self, s)
    s:reserve(1)
    game.debug_print("hit cam")
    s[-1] = self:take_over_camera()
    s:wait(450)
    game.release_camera(s[-1]) -- the old mode is not looked at, the camera always follows Blasto again
    self:on_event(at("hitcam"), event.hit)
end)
