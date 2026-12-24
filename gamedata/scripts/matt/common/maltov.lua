-- Script maltov (OBJ) of the item COMMON in MATT.
-- A thrown bomb ("Molotov"): the fire and ice grenades of enemies (shots 25 and 26) and the flame and ice bombs of the
-- player (30 and 31). It flies in an arc and explodes at whatever it meets; in water it only fizzles.
-- script_int_a: not 0 = the muzzle was inside of a wall. script_short_a: life time in frames.
-- script_short_c: keeps the damage until the explosion.
script("maltov", "OBJ", function(self, s)
    self:attach_shadow()
    self.width = 200
    self.height = 200
    self.depth = 200
    self.script_short_c = self.damage
    -- No drag: the arc comes from the gravity alone.
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 25
    self.no_object_collision = 1
    -- Fired into a wall: explodes at once.
    if self.script_int_a ~= 0 then
        return s:jump(part.on_hit)
    end
    self.script_short_a = 80
    self:spawn_sibling(part.vanish_after_flight)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_hit, event.touched_wall)
    self:on_event(part.on_hit, event.touched_ground)
    s:set_script_name("main")
    -- Walls, floors and the polygons of moving platforms.
    self.collision_mask = 131
    while true do
        self:update_shot_trail()
        -- In spite of its name the command gives the height of the water. y grows downwards: below the surface it is
        -- over.
        self.water_y = game.get_ground_height(self.pos_x, self.pos_z)
        if self.water_y < self.pos_y then
            break
        end
        s:wait(1)
    end
    self:spawn(part.fizzle_in_water)
end)

-- Under the surface: smoke, bubbles and a sound, no explosion.
function part.fizzle_in_water(self, s)
    game.create_emitter(27, self.pos_x, self.pos_y, self.pos_z, 12, 0)
    game.create_emitter(0, self.pos_x, self.pos_y, self.pos_z, 12, 0)
    self:play_sound("amfx", 29)
    self:remove_all_triggers()
    s:stop_other_scripts()
    s:wait(1)
    self:remove_self_with_respawn(-1)
end

-- It met an actor, a wall or the floor: explodes. The bomb itself becomes the blast, a large box that does the damage
-- in the one frame before it is removed. s[-1]: number of the weapon.
function part.on_hit(self, s)
    local _
    s:reserve(1)
    self:stop_script("main")
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.touched_ground)
    -- 8 = shot of an enemy; the blast of the player's bombs is a quarter larger. bottom_offset is half of the height,
    -- so the box is around the bomb.
    if self.collision_kind ~= 8 then
        self.width = 3000
        self.height = 4000
        self.depth = 3000
        self.bottom_offset = 2000
    else
        self.width = 2400
        self.height = 3200
        self.depth = 2400
        self.bottom_offset = 1600
    end
    self.damage = self.script_short_c
    self:explode_shot()
    -- The lowest byte of the code is the weapon: 31 ice bomb, 26 ice grenade.
    s[-1] = self.shot_code & 255
    if s[-1] == 31 or s[-1] == 26 then
        -- The effect starts 250 above the bomb. The game runs it, as the bomb is gone soon.
        local effect_x = self.pos_x
        local effect_y = i32(self.pos_y - 250)
        local effect_z = self.pos_z
        local game_object = s:with(game)
        game_object:spawn(at("iceFX"), effect_x, effect_y, effect_z)
        _ = s:end_with()
    elseif s[-1] ~= 30 then
        -- Fire grenade of an enemy (25): the small effect, that is what the 1 says.
        local effect_x = self.pos_x
        local effect_y = i32(self.pos_y - 250)
        local effect_z = self.pos_z
        local game_object = s:with(game)
        game_object:spawn(at("fireFX"), effect_x, effect_y, effect_z, 1)
        _ = s:end_with()
    else
        -- Flame bomb of the player (30): the full effect with a flash of the screen and rings.
        local effect_x = self.pos_x
        local effect_y = i32(self.pos_y - 250)
        local effect_z = self.pos_z
        local game_object = s:with(game)
        game_object:spawn(at("fireFX"), effect_x, effect_y, effect_z, 0)
        _ = s:end_with()
    end
    s:wait(1)
    self:remove_self()
end

-- Beside the flight: a bomb that met nothing in its time goes away without an explosion.
function part.vanish_after_flight(self, s)
    s:wait(self.script_short_a)
    self:stop_script("main")
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.touched_ground)
    self:remove_self()
end
