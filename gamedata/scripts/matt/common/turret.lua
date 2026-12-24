-- Script TURRET (OBJ) of the item COMMON in MATT.
-- A turret that lies in the ground (DESERT1, DESRTANT, SPIRE1, FORT8). When the player is nearer than 2000 it comes up,
-- turns and shoots flying mines, and goes down again; so on for ever. It can be hit while it is up.
-- script_int_b: height of its position when it is up. script_int_c: the direction it was placed in.
-- script_short_a: counter. script_short_b: mines of the next attack, 4, 2, 1 and again 4.
-- object_a: a hidden mine, the newest mine, or who hit it.
script("TURRET", "OBJ", function(self, s)
    -- 1: weak shots bounce off. 2: is not frozen or burnt, it dies by its own script.
    self:set_actor_flags(2 | (self:get_actor_flags() | 1))
    self.damage = 6000
    self.collision_mask = 4
    self.health = 2000
    self.no_object_collision = 1
    self:set_turn_divisor(4)
    self.script_short_b = 4
    self.script_int_b = self.pos_y - sar(self.height, 1)
    self.script_int_c = self.rot_y
    -- Only what is above its place is drawn, so that it can sink into the ground.
    self.clip_top_y = self.pos_y - 100000
    self.clip_bottom_y = self.pos_y
    self.width = sar(self.width, 2)
    -- Until the first attack it stands half of its height above the place it has when it is up; the reason is not
    -- known.
    self.pos_y = self.pos_y - self.height
    self:on_event(part.on_hit, event.hit, 1)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("MINE", 1)
end)

-- The model of the mines is there. A hidden one hangs on the turret, so that it stays loaded. Waits for the player.
function part.on_model_loaded(self, s)
    self.object_a = self:spawn_attached_actor("MINE", "", 7240045)
    self.object_a.hidden = 1
    while true do
        if 4000000 >= self.player_distance_squared then
            return s:jump(part.come_up)
        end
        s:wait(10)
    end
end

-- Comes up within 20 frames.
function part.come_up(self, s)
    self:set_sense_flags(16)
    -- 2048: a target, now it can be hit.
    self.collision_kind = 2048
    self.script_short_a = 20
    self:spawn_sibling(part.turn_to_player_half_way)
    self:play_sound("amfx", 35)
    while true do
        local steps_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if steps_left == 0 then
            break
        end
        self.pos_y = self.script_int_b + self.script_short_a * sar(self.height, 4)
        s:wait(1)
    end
    self:clear_sense_flags(16)
    self:spawn(part.attack)
end

-- Beside the attack: turns, to the left or to the right by chance. s[-1]: angle per frame.
function part.rotate(self, s)
    s:reserve(1)
    s:set_script_name("rotate")
    s[-1] = 50
    if game.random(2) ~= 0 then
        s[-1] = s[-1] * -1
    end
    while true do
        self.rot_y = self.rot_y + s[-1]
        s:wait(1)
    end
end

-- Shoots its mines, one per second, and goes down again.
function part.attack(self, s)
    self:spawn(part.rotate)
    self.script_short_a = self.script_short_b
    -- The next attack has half as many; after a single one it begins with 4 again.
    local mines_now = self.script_short_b
    if mines_now ~= 4 then
        if mines_now ~= 2 then
            self.script_short_b = 4
        else
            self.script_short_b = 1
        end
    else
        self.script_short_b = 2
    end
    while true do
        local mines_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if mines_left == 0 then
            break
        end
        self.object_a = self:spawn_actor("MINE", "spat")
        self.object_a.pos_x = self.pos_x
        self.object_a.pos_y = self.pos_y - 400
        self.object_a.pos_z = self.pos_z
        self.object_a.rot_y = self.rot_y
        self.object_a.damage = 800
        self:play_sound(game.get_enemy_sound_bank(), 9)
        s:wait(30)
    end
    self.script_short_a = 1
    self:stop_script("rotate")
    -- Down within 19 frames, back to the direction it was placed in.
    self.rot_y = self.rot_y & 4095
    while true do
        local still_sinking = b2i(self.script_short_a < 20)
        self.script_short_a = self.script_short_a + 1
        if still_sinking == 0 then
            break
        end
        self.pos_y = self.script_int_b + self.script_short_a * sar(self.height, 4)
        self.rot_y = self.rot_y + sar(i32(self.script_int_c - self.rot_y), 4)
        s:wait(1)
    end
    -- In the ground nobody can hit it. It comes up again after 20 frames, also when the player has gone.
    self.collision_kind = 0
    s:wait(20)
    self:spawn(part.come_up)
end

-- Something hit it. s[-1]: who. Only shots of the player (4), blasts (512) and spent shots (4096) count here.
function part.on_hit(self, s)
    local _
    s:reserve(1)
    self.object_a = s[-1]
    if self.object_a.collision_kind & 4612 == 0 then
        return
    end
    -- Everything but the rapid fire (2) and the pistol without a charge (1): splinters.
    if self.object_a.shot_code & 255 ~= 2 and (self.object_a.shot_code & 255 ~= 1 or self.object_a.shot_code & 65280 ~= 0) then
        game.set_emitter_color(game.create_emitter(8, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z, 16, 50), 40, 40, 40)
        return
    end
    local shot = s:with(self.object_a)
    -- Those bounce off. 30 is event.deflected.
    shot:raise_event(30)
    _ = s:end_with()
    self:spawn("ricoSnd")
end

-- Its end: blue-green splinters and four explosions one above the other.
function part.on_killed(self, s)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y - 450, self.pos_z, 30, 0), 0, 70, 70)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y - 750, self.pos_z, 30, 0), 0, 70, 70)
    game.set_billboard_size(self:create_billboard(1, self.pos_x + 100, self.pos_y, self.pos_z, 0), 90)
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y - 300, self.pos_z - 90, 0), 70)
    game.set_billboard_size(self:create_billboard(1, self.pos_x - 60, self.pos_y - 600, self.pos_z, 0), 110)
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y - 900, self.pos_z + 30, 0), 80)
    self:play_sound("amfx", 5)
    self:set_respawn_delay(-1)
    self:remove_self_with_respawn(-1)
end

-- Beside the coming up: from the middle on it turns to the player.
function part.turn_to_player_half_way(self, s)
    s:wait(sar(self.script_short_a, 1))
    self:replace_sense_flags(16)
    self:turn_to_player()
end
