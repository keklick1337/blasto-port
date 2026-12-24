-- Script DOIDLES (OBJ) of the item COMMON in PATHS.
-- An enemy as an actor in a scene: another script gives him orders through the shared value DOIDLES of his number.
-- Below 1000 it is the animation to play, from 1000 on an order (see below), -1 = nothing.
-- script_int_a: his number, script_int_b: not 0 = he is invisible at first. No level of the game has one.
script("DOIDLES", "OBJ", function(self, s)
    local found
    s:reserve(1)
    self.creator = game.player -- so setupAI does not let him appear by teleport
    s:call(at("setupAI"))
    self:set_sense_flags(65536) -- runs his animation
    self:set_sense_flags(262144) -- keeps to his ground
    self.collision_mask = self.collision_mask | 2 -- floors carry him
    self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
    self:spawn_sibling(at("DoIdle"))
    found, s[-1] = self:get_shared_value("DOIDLES", self.script_int_a)
    if found == 0 then
        self:create_shared_value("DOIDLES", self.script_int_a, -1)
    end
    if self.script_int_b ~= 0 then
        self:set_shared_value("DOIDLES", self.script_int_a, 1003)
    end
    s:call(part.on_shared_value_changed)
    if self.hidden == 0 then
        self:spawn("tportin", 1)
    end
end)

-- A shared value has changed: carries out the order. After a shot it is set back to -1.
-- s[-5]: the order, s[-3] to s[-1]: muzzle of the weapon, s[-4]: a flash.
function part.on_shared_value_changed(self, s)
    s:reserve(5)
    local result
    result, s[-5] = self:get_shared_value("DOIDLES", self.script_int_a)
    if result == 0 then
        s[-5] = -1
    end
    result = b2i(s[-5] == -1)
    if result ~= 0 then
        return s:ret(result)
    end
    if s[-5] < 1000 then
        return s:ret(self:set_anim(s[-5]))
    end
    result = s[-5]
    if result == 1000 then -- fire the first weapon
        local muzzle_x, muzzle_y, muzzle_z = self:get_character_muzzle(0)
        s[-3] = muzzle_x
        s[-2] = muzzle_y
        s[-1] = muzzle_z
        local shot_kind = self:get_character_weapon(0)
        self:fire_shot_from_bone_offset(self.shot_parameter, shot_kind, s[-3], s[-2], s[-1])
        result = self:set_shared_value("DOIDLES", self.script_int_a, -1)
    elseif result == 1001 then -- fire the second weapon
        local muzzle_x, muzzle_y, muzzle_z = self:get_character_muzzle(1)
        s[-3] = muzzle_x
        s[-2] = muzzle_y
        s[-1] = muzzle_z
        local shot_kind = self:get_character_weapon(1)
        self:fire_shot_from_bone_offset(self.shot_parameter, shot_kind, s[-3], s[-2], s[-1])
        result = self:set_shared_value("DOIDLES", self.script_int_a, -1)
    elseif result == 1002 then -- go away for good with a flash
        s[-4] = self:create_billboard(8, self.pos_x, self.pos_y - idiv(self.height, 2) + self.bottom_offset, self.pos_z, 0)
        game.set_billboard_size(s[-4], 100)
        self:set_respawn_delay(-1)
        self:remove_self()
        result = -1
    elseif result == 1003 then -- be invisible, without a shadow
        self.floor_found = 0
        self.hidden = 1
        self.collision_kind = 0
        result = 0
    elseif result == 1004 then -- be visible; 2 = an enemy, can be shot
        self.floor_found = 1
        self.hidden = 0
        self.collision_kind = 2
        result = 2
    elseif result == 1005 then -- the same, coming in by teleport
        self:spawn(at("tportin"), 1)
        self.floor_found = 1
        self.hidden = 0
        self.collision_kind = 2
        result = 2
    elseif result == 1006 then -- go away for good
        self:set_respawn_delay(-1)
        self:remove_self()
        result = -1
    elseif result == 1007 then -- become a usual enemy
        s:call(part.become_walker)
        result = s.result
    elseif result == 1008 then -- become one when Blasto comes near
        self:on_event(part.become_walker, event.player_near)
    end
    return s:ret(result)
end

-- From now on he is a usual enemy and takes no more orders.
function part.become_walker(self, s)
    local player
    self:remove_trigger(event.shared_value_changed, part.on_shared_value_changed)
    self.creator = game.player
    player = game.player
    self:spawn("walker")
    return s:ret(player)
end
