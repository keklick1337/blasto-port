-- Script fyrball (OBJ) of the item COMMON in MATT.
-- A ball of fire that is thrown and flies in an arc, for example out of the holes in the walls (TFIREBL). At most
-- three are there at a time: all of them are in one group, whose object_a holds their number.
-- script_short_a: frames left.
script("fyrball", "OBJ", function(self, s)
    self:join_group("FYRBALL", 0, "")
    if self.group.object_a > 2 then
        self:remove_self_with_respawn(-1)
        return
    end
    self.group.object_a = self.group.object_a + 1
    self.width = 200
    self.height = 200
    self.depth = 200
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_hit, event.touched_wall)
    self:on_event(part.on_hit, event.touched_ground)
    s:set_script_name("main")
    self:enable_sense_update()
    -- Sense 131072: stays when the player is far away.
    self:replace_sense_flags(131072)
    -- 4224 = 0x1080: tested along its way, moving platforms and doors count. A drag of 4096 keeps the whole speed.
    self.collision_mask = 4224
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.script_short_a = 100 + game.random(20)
    while true do
        local goes_on = b2i(self.script_short_a > 0)
        self.script_short_a = self.script_short_a - 1
        if goes_on == 0 then
            break
        end
        self:update_shot_trail()
        s:wait(1)
    end
    return s:jump(part.explode)
end)

-- It touched an actor, a wall or the ground.
function part.on_hit(self, s)
    self:stop_script("main")
    return s:jump(part.explode)
end

-- The end of the ball; the group has one less.
function part.explode(self, s)
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_ground)
    self:remove_trigger(event.touched_wall)
    self:explode_shot()
    self:remove_self()
    self.group.object_a = self.group.object_a - 1
end
