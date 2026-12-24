-- Script ObjCam (OBJ) of the item COMMON in MATT.
-- A camera for scenes. It follows the actor that made it (creator) at the distance the creator keeps in its vector_a,
-- and takes over the picture. Used by the scenes ShipCam and EPodCam.
-- vector_c: how slowly it follows on each axis, 1 / n of the way per frame. script_int_a: how fast it turns, n / 4096
-- of the way per frame; the game itself turns the picture to this actor by 1 / n of the way.
script("ObjCam", "OBJ", function(self, s)
    -- 0x20000: stays when the player is far away.
    self:replace_sense_flags(131072)
    self:on_event(part.end_scene, event.deflected)
    s:set_script_name("main")
    -- Looks down a little.
    self.rot_x = -300
    -- Nothing set: goes along at once, but turns hardly at all.
    if self.vector_c_x == 0 then
        self.vector_c_x = 1
    end
    if self.vector_c_y == 0 then
        self.vector_c_y = 1
    end
    if self.vector_c_z == 0 then
        self.vector_c_z = 1
    end
    if self.script_int_a == 0 then
        self.script_int_a = 1
    end
    while true do
        self:take_over_camera()
        self.pos_x = game.approach(self.pos_x, self.creator.vector_a_x + self.creator.pos_x, self.vector_c_x)
        self.pos_y = game.approach(self.pos_y, self.creator.vector_a_y + self.creator.pos_y, self.vector_c_y)
        self.pos_z = game.approach(self.pos_z, self.creator.vector_a_z + self.creator.pos_z, self.vector_c_z)
        self.rot_y = game.turn_angle_toward(self.rot_y, self.creator.rot_y, self.script_int_a)
        s:wait(1)
    end
end)

-- The creator sends the event deflected when the scene is over. With this actor gone the game's own camera goes back to
-- the player.
function part.end_scene(self, s)
    self:stop_script("main")
    self:remove_self()
end
