-- Script EPDCAM (OBJ) of the item EPODSEQ in DYLAN.
-- The camera of the scene in SP3TOSWP in which the capsule leaves for the desert. "Epod" makes this actor without a
-- model at the capsule. It moves itself, watches the door and the bridge close, and starts "EPODROP" on the capsule
-- and its door.
-- script_short_a: counts the steps of a camera movement; it is counted down first, so 15 makes 14 steps.
-- script_int_a and script_int_b are set but never read.
script("EPDCAM", "OBJ", function(self, s)
    local _
    self:enable_sense_update()
    self:replace_sense_flags(16) -- 0x10: turns to the player, with divisor 1 at once
    self:set_turn_divisor(1)
    self:turn_to_player()
    self.script_int_a = 2
    self.script_int_b = 2
    self.pos_x = self.pos_x - 5000
    self.pos_y = self.pos_y - 1000
    self.pos_z = self.pos_z - 2000
    s:wait(2)
    self:replace_sense_flags(131072) -- 0x20000: stays when the player is far away; no more turning
    self.rot_x = self.rot_x - 256
    self:take_over_camera()
    s:wait(19)
    -- The door beside the capsule (script EDOOR) swings, and TDRAWBR 0 lets the bridge go up ("DRAWBR").
    repeat
        s:wait(1)
        self.object_a = game.find_actor_by_model("DOOR1")
    until self.object_a ~= 0
    local door = s:with(self.object_a)
    door:raise_event(30) -- event.deflected, here "now"
    _ = s:end_with()
    self:set_shared_value("TDRAWBR", 1, 0)
    s:wait(19)
    repeat
        s:wait(1)
        self.object_a = game.find_actor_by_model("DOOR1")
    until self.object_a ~= 0
    -- Door and capsule leave together: each runs the same script.
    door = s:with(self.object_a)
    door:spawn("EPODROP")
    _ = s:end_with()
    local capsule = s:with(self.creator)
    capsule:spawn("EPODROP")
    _ = s:end_with()
    s:wait(10)
    -- 14 frames: the camera goes up beside the capsule and tilts.
    self.script_short_a = 15
    while true do
        self.script_short_a = self.script_short_a - 1
        if self.script_short_a == 0 then
            break
        end
        self.pos_x = self.pos_x + 250
        self.pos_y = self.pos_y - 300
        self.pos_z = self.pos_z + 100
        self.rot_x = self.rot_x - 40
        s:wait(1)
    end
    s:wait(22)
    -- 49 frames: it goes down after the falling capsule.
    self.script_short_a = 50
    while true do
        self.script_short_a = self.script_short_a - 1
        if self.script_short_a == 0 then
            break
        end
        self.pos_y = self.pos_y + 300
        s:wait(1)
    end
    self:remove_self()
end)
