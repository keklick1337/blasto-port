-- Script SHIP (OBJ) of the item COMMON in MATT.
-- Blasto's rocket in SPORT1, the beginning of the game. The first time it flies in and lands (theShip, with the camera
-- of ShipCam); later it just stands there. The shared value "BLASTO" 0 says that the landing was seen.
script("SHIP", "OBJ", function(self, s)
    local landing_seen
    self.rot_y = 1024
    -- What the value holds does not matter here, only whether there is one.
    landing_seen, self.script_short_a = self:get_shared_value("BLASTO", 0)
    if landing_seen == 0 then
        self:spawn(part.fade_in_engine)
        self:on_event(part.end_landing, event.deflected)
        s:load_module_item("", "ShipCam", 1)
        self:spawn("theShip")
    end
end)

-- The noise of the engine (bl01, 40) comes up from silence within 40 frames.
function part.fade_in_engine(self, s)
    game.fade_sound_volume("bl01", 40, 0, 0, 2)
    game.play_sound_with_volume("bl01", 40, 0)
    game.fade_sound_volume("bl01", 40, 127, 40, 2)
end

-- ShipCam sends the event deflected when the player skips the scene: the rocket stands at its place at once.
-- s[-1]: the old shared value, not used.
function part.end_landing(self, s)
    local landing_seen, _
    s:reserve(1)
    s:stop_other_scripts()
    _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(0)
    self.forward_speed = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    landing_seen, s[-1] = self:get_shared_value("BLASTO", 0)
    if landing_seen == 0 then
        self:create_shared_value("BLASTO", 0, 1)
    end
    s:wait(10)
    -- 0x20000 kept it in the level when the player was far away.
    self:clear_sense_flags(131072)
end
