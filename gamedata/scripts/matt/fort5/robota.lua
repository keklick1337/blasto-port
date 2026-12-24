-- Script ROBOTA (OBJ) of the item FORT5 in MATT.
-- The legs of the large robot. They are an actor of their own, attached to the body (ROBOTB, their parent), and take
-- each tick the frame of the animation from it.
script("ROBOTA", "OBJ", function(self, s)
    self:on_event(part.on_deflected, event.deflected)
    self:apply_character_defaults()
    -- Shots and touches count for the body only.
    self.collision_kind = 0
    self:enable_sense_update()
    -- 0x30000: the animation runs, and it stays when the player is far away.
    self:set_sense_flags(196608)
    s:set_script_name("main")
    while true do
        self.rot_y = 0
        self.pos_x = 0
        self.pos_y = 0
        self.pos_z = 0
        self.anim_frame = self.parent.anim_frame
        self.anim_next_frame = self.parent.anim_next_frame
        s:wait(1)
    end
end)

-- Event 30 from the body: the robot falls to pieces. Ending 15 of the script death is that of the robot; for an
-- attached actor it only hides and removes it.
function part.on_deflected(self, s)
    self:stop_script("main")
    self:spawn(at("death"), 15)
end
