-- Script ZHEART (OBJ) of the item ZMAIN in PATHS.
-- One of the two hearts of the swamp boss: a target without a picture at his side. A hit counts only when the player
-- stands on that side of the boss; from elsewhere the shot bounces off. The boss (creator) keeps the health.
-- script_short_a: which heart, 1 at x = 1500 of the boss, 2 at x = -1500. object_a: the shot that hit it.
script("ZHEART", "OBJ", function(self, s)
    s:reserve(1)
    -- 0x800: a target.
    self.collision_kind = 2048
    self.health = 2000
    self:set_body_size(900, 1200, 900)
    self.collision_mask = 4
    self:on_event(part.on_hit, event.hit, 1)
    -- 0x20000: stays when the player is far away.
    self:replace_sense_flags(131072)
    -- 2 = event.killed, of the boss.
    local boss = s:with(self.creator)
    boss:on_event(part.remove_hearts, 2)
    boss = s:end_with()
    s:set_script_name("control")
    -- Stays at its place on the boss, however he turns.
    while true do
        if self.script_short_a ~= 1 then
            self.work_vector_x = -1500
        else
            self.work_vector_x = 1500
        end
        self.work_vector_y = -700
        self.work_vector_z = 0
        self:rotate_vector(self.creator.rot_x, self.creator.rot_y, self.creator.rot_z)
        self.pos_x = self.creator.pos_x + self.work_vector_x
        self.pos_y = self.creator.pos_y + self.work_vector_y
        self.pos_z = self.creator.pos_z + self.work_vector_z
        s:wait(1)
    end
end)

-- Runs on the boss when he is dead: takes both hearts away and ends the music of the fight.
-- object_b, object_c: the hearts of the boss.
function part.remove_hearts(self, s)
    local heart
    if self.object_b ~= 0 then
        heart = s:with(self.object_b)
        heart:remove_self()
        heart = s:end_with()
    end
    self.object_b = 0
    if self.object_c ~= 0 then
        heart = s:with(self.object_c)
        heart:remove_self()
        heart = s:end_with()
    end
    self.object_c = 0
    -- Variable 7 of the music: 0 = no fight with a boss.
    game.set_music_variable(7, 0)
end

-- Something touched it, s[-2]. s[-1]: direction of the boss minus the direction from him to the player, so where the
-- player stands around him (4096 = a full turn).
function part.on_hit(self, s)
    s:reserve(2)
    self.health = 2000
    self.object_a = s[-2]
    -- 0x1204: shot of the player (4), blast (0x200), 0x1000.
    if self.object_a.collision_kind & 4612 ~= 0 then
        local boss_yaw = self.creator.rot_y
        local boss_x = self.creator.pos_x
        local x_from_player = i32(boss_x - game.get_player_x())
        local boss_z = self.creator.pos_z
        s[-1] = boss_yaw - self:angle_to(x_from_player, boss_z - game.get_player_z()) & 4095
        -- 45 degrees to either side of a quarter turn count, 512 to 1536 for heart 2, 2560 to 3584 for heart 1.
        -- From elsewhere: event 30 (deflected) to the shot.
        if self.script_short_a ~= 1 then
            if s[-1] < 512 or s[-1] > 1536 then
                local shot = s:with(self.object_a)
                shot:raise_event(30)
                shot = s:end_with()
                return
            end
        elseif s[-1] < 2560 or 3584 < s[-1] then
            local shot = s:with(self.object_a)
            shot:raise_event(30)
            shot = s:end_with()
            return
        end
        -- Tells the boss which heart was hit: event 30 for heart 1, 31 for heart 2.
        if self.script_short_a == 1 then
            local boss = s:with(self.creator)
            boss:raise_event(30)
            boss = s:end_with()
        end
        if self.script_short_a == 2 then
            local boss = s:with(self.creator)
            boss:raise_event(31)
            boss = s:end_with()
        end
        -- Green smoke (3) and drops (15) where the shot is.
        game.create_emitter(3, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z, 12, 250)
        game.set_emitter_color(game.create_emitter(15, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z, 12, 250), 100, 120, 0)
    end
end
