-- Script adjXRot (OBJ) of the item COMMON in MATT.
-- Tilts an actor up or down to a given pitch, a fixed step per frame. The scene of the arrival in the
-- desert (EPodCam) uses it for the camera.
-- s[-2]: the pitch to reach, s[-1]: the step per frame.
script("adjXRot", "OBJ", function(self, s)
    s:reserve(2)
    -- Only one of them at a time: a new one ends the one before.
    self:stop_script("camXRot")
    s:set_script_name("camXRot")
    s[-1] = math.abs(s[-1])
    while i32(math.abs(i32(self.rot_x - s[-2]))) > s[-1] do
        if s[-2] >= self.rot_x then
            self.rot_x = self.rot_x + s[-1]
        else
            self.rot_x = self.rot_x - s[-1]
        end
        s:wait(1)
    end
    -- What is left is less than a step.
    self.rot_x = s[-2]
end)
