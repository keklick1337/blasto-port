-- Script byeRoof (OBJ) of the item FORT5 in MATT.
-- The roof comes down: runs on the player while the large robot explodes (started by the script death) and lets blocks
-- of stone (fallblk) fall in front of him, one every 4 ticks.
script("byeRoof", "OBJ", function(self, s)
    s:reserve(4)
    s:set_script_name("byeRoof")
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
    s[-1] = 0
    while true do
        self.object_a = self:spawn_actor("FALLBLK", "fallblk")
        -- s[-4], s[-3], s[-2]: the point 2500 in front of the player. The block comes from up to 2000 beside it and
        -- 5000 above him.
        s[-4] = 0
        s[-3] = 0
        s[-2] = 2500
        s[-4], s[-3], s[-2] = self:local_to_world(s[-4], s[-3], s[-2], 1)
        local middle_x = s[-4]
        self.object_a.pos_x = middle_x + game.random(4000) - 2000
        local middle_z = s[-2]
        self.object_a.pos_z = middle_z + game.random(4000) - 2000
        self.object_a.pos_y = self.pos_y - 5000
        s:wait(4)
    end
end)

-- Ends it one second after the shared value ROBOSS was set: the robot is destroyed. s[-1]: the value.
function part.on_shared_value_changed(self, s)
    s:reserve(1)
    local found
    found, s[-1] = self:get_shared_value("ROBOSS", 0)
    if found ~= 0 then
        if s[-1] ~= 0 then
            s:wait(30)
            self:stop_script("byeRoof")
            return
        end
    end
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end
