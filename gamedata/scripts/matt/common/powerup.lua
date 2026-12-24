-- Script powerup (OBJ) of the item COMMON in MATT.
-- A pickup: weapons, health, lives, jetpack, fuel, god mode, invisibility; which one follows from the third letter of
-- its model's name. It turns on its place until the player touches it, then rises and vanishes.
-- The game also starts this script on an invisible actor to give the player a weapon at once.
-- script_short_a: what it is, a number of a weapon (1 to 8) or 19 and more.
-- script_short_b: 3 = made by the game to give something at once. Only then script_short_c is the ammunition and
-- script_short_d has bits: 1 endless, 2 silent, 4 no remark.
-- script_int_a: not 0 = comes back after a time (jetpack, xenomatic). script_int_d: counter of the end.
script("powerup", "OBJ", function(self, s)
    self.no_object_collision = 1
    -- Nobody can take it before it has appeared.
    self.collision_mask = 0
    self.collision_kind = 0
    self.hidden = 1
    if self.script_short_b ~= 3 then
        -- 2: only tells what it is.
        self.script_short_a = self:collect_powerup(2)
    end
    -- The turning model on the display and the weapon in his hand need a model of their own: it is fetched first.
    local kind = self.script_short_a
    if kind == 3 then
        self:on_event(part.on_flame_thrower_loaded, event.model_loaded)
        self:request_model("FLAME", 1)
    elseif kind == 7 then
        self:on_event(part.on_nuke_loaded, event.model_loaded)
        self:request_model("NUKE1", 1)
    elseif kind == 4 then
        self:on_event(part.on_heat_seeker_loaded, event.model_loaded)
        self:request_model("HEAT", 1)
    elseif kind == 2 then
        self:on_event(part.on_rapid_fire_loaded, event.model_loaded)
        self:request_model("RAPID", 1)
    elseif kind == 6 then
        self:on_event(part.on_freezer_loaded, event.model_loaded)
        self:request_model("FREEZE", 1)
    elseif kind == 5 then
        self:on_event(part.on_xenomatic_loaded, event.model_loaded)
        self:request_model("INSTA", 1)
    elseif kind == 8 then
        self:on_event(part.on_mega_blast_loaded, event.model_loaded)
        self:request_model("MEGA", 1)
    elseif kind ~= 24 then
        -- All that needs no other model.
        self:spawn(part.appear)
    else
        self:on_event(part.on_jetpack_loaded, event.model_loaded)
        self:request_model("JETPACK", 0)
    end
end)

-- The model is there. An invisible actor with it hangs on the pickup, so that it stays loaded; the pickup appears.
-- The seven parts below do the same for the other models.
function part.on_flame_thrower_loaded(self, s)
    self:spawn_attached_actor("FLAME", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The model NUKE1 of weapon 7 is there.
function part.on_nuke_loaded(self, s)
    self:spawn_attached_actor("NUKE1", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The model HEAT of weapon 4 is there.
function part.on_heat_seeker_loaded(self, s)
    self:spawn_attached_actor("HEAT", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The model RAPID of weapon 2 is there.
function part.on_rapid_fire_loaded(self, s)
    self:spawn_attached_actor("RAPID", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The model FREEZE of weapon 6 is there.
function part.on_freezer_loaded(self, s)
    self:spawn_attached_actor("FREEZE", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The model INSTA of weapon 5 is there.
function part.on_xenomatic_loaded(self, s)
    self:spawn_attached_actor("INSTA", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The model MEGA of weapon 8 is there.
function part.on_mega_blast_loaded(self, s)
    self:spawn_attached_actor("MEGA", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The model of the jetpack is there.
function part.on_jetpack_loaded(self, s)
    self:spawn_attached_actor("JETPACK", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- Shows the pickup with a flash of light and waits for the player. One made by the game is taken at once.
function part.appear(self, s)
    if self.script_short_b == 3 then
        self:spawn(part.on_used)
        return
    end
    self:spawn("tportin", 0)
    self.hidden = 0
    self:load_powerup_weapon_textures()
    self:attach_shadow()
    self.width = 250
    self.height = 250
    self.depth = 200
    -- Two frames with floors and moving platforms, then it hangs 200 above its place. The kind 32 is a pickup.
    self.collision_mask = 130
    s:wait(2)
    self.collision_mask = 0
    self.collision_kind = 32
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    self.pos_y = self.pos_y - 200
    self:on_event(part.on_used, event.used)
    -- Turns until it is taken.
    while true do
        self.rot_y = self.rot_y + 50
        s:wait(1)
    end
end

-- He could not take it (he has no jetpack for the fuel, for example): after 10 frames he can try again.
function part.offer_again(self, s)
    s:wait(10)
    self:remove_trigger(event.used)
    self:on_event(part.on_used, event.used)
end

-- The player touched it: gives it to him and chooses the effect and the time until it comes back.
-- s[-7]: type of the billboard of the effect, s[-6]: type of its emitter, -1 = none. s[-5], s[-4], s[-3]: colour of the
-- billboard. s[-2]: the billboard. s[-1]: frames until it comes back, -1 = never.
function part.on_used(self, s)
    local _
    s:reserve(7)
    if self.script_short_b ~= 3 then
        -- 0: takes it. 69 = refused.
        self.script_short_a = self:collect_powerup(0)
        if self.script_short_a == 69 then
            return s:jump(part.offer_again)
        end
    else
        -- 3: what it is stands in script_short_a.
        self:collect_powerup(3)
    end
    s[-7] = -1
    s[-6] = -1
    s[-5] = 100
    s[-4] = 100
    s[-3] = 100
    s[-2] = 0
    s[-1] = -1
    self.collision_kind = 0
    self.object_a = game.player
    local kind = self.script_short_a
    -- 70: a mega blast while he has one. 666: health, a life or a weapon he has already: collect_powerup has done all.
    if kind ~= 70 then
        if kind ~= 666 then
            -- A stronger pistol: red light. Gives him the pistol into the hand.
            if kind == 1 then
                s[-7] = 5
                s[-5] = 150
                s[-4] = 0
                s[-3] = 0
                _ = s:with(self.object_a)
                s:call(at("addgun"))
                _ = s.subject
                _ = s:end_with()
                return s:jump(part.rise_and_vanish)
            end
            -- Flame thrower: steam of plasma.
            if kind == 3 then
                s[-6] = 5
                return s:jump(part.rise_and_vanish)
            end
            -- Xenomatic: green rings. 1800 frames are a minute.
            if kind == 5 then
                if self.script_int_a ~= 0 then
                    s[-1] = 1800
                end
                s[-7] = 13
                s[-5] = 0
                s[-4] = 140
                s[-3] = 80
                return s:jump(part.rise_and_vanish)
            end
            if kind ~= 8 then
                if kind ~= 7 then
                    -- Heat seeker: explosion.
                    if kind == 4 then
                        s[-7] = 1
                        s[-5] = 100
                        s[-4] = 100
                        s[-3] = 100
                        return s:jump(part.rise_and_vanish)
                    end
                    -- Freezer: blue sparks.
                    if kind == 6 then
                        s[-6] = 16
                        return s:jump(part.rise_and_vanish)
                    end
                    -- Rapid fire: sparks of plasma.
                    if kind == 2 then
                        s[-6] = 1
                        return s:jump(part.rise_and_vanish)
                    end
                    -- Fuel and the like: a cloud of dust.
                    if kind ~= 24 then
                        s[-6] = 11
                        return s:jump(part.rise_and_vanish)
                    end
                    -- Jetpack. 2160000 frames are 20 hours, so as good as never.
                    if self.script_int_a ~= 0 then
                        s[-1] = 2160000
                    end
                    -- What character 0 means here is not known; he cannot take the jetpack then.
                    if self.object_a.character_id == 0 then
                        return s:jump(part.offer_again)
                    end
                    local player = s:with(self.object_a)
                    player:spawn("jetpac")
                    _ = s:end_with()
                    return s:jump(part.rise_and_vanish)
                end
            else
                -- The mega blast comes back after a minute.
                s[-1] = 1800
            end
            -- Mega blast and nuke: the bright picture of a heat shot.
            s[-7] = 26
            s[-5] = 150
            s[-4] = 150
            s[-3] = 150
            return s:jump(part.rise_and_vanish)
        end
    else
        -- The mega blast he had already comes back after a minute.
        s[-1] = 1800
    end
    -- Everything else: a cloud of dust.
    s[-6] = 11
    return s:jump(part.rise_and_vanish)
end

-- The end of every pickup that was taken. s[-7] to s[-1] as above.
function part.rise_and_vanish(self, s)
    -- A special weapon: its name and its turning model on the display, unless it was given silently. 666 makes the
    -- model.
    if self.script_short_a >= 2 and self.script_short_a <= 8 and self.script_short_d & 2 == 0 then
        self:draw_weapon_banner(self.script_short_a, 666)
    end
    -- One made by the game is invisible and just goes.
    if self.script_short_b ~= 3 then
        self:set_respawn_delay(s[-1])
        self.script_int_d = 0
        -- 10 frames up, turning quicker.
        while true do
            local still_rising = b2i(self.script_int_d < 10)
            self.script_int_d = self.script_int_d + 1
            if still_rising == 0 then
                break
            end
            self.pos_y = self.pos_y - 100
            self.rot_y = self.rot_y + 250
            s:wait(1)
        end
        if -1 < s[-6] then
            game.create_emitter(s[-6], self.pos_x, self.pos_y - 200, self.pos_z, 30, 0)
        end
        if -1 < s[-7] then
            local billboard = self:create_billboard(s[-7], self.pos_x, self.pos_y - 200, self.pos_z, 0)
            s[-2] = billboard
            if billboard ~= 0 then
                game.set_billboard_size(s[-2], 50)
                game.set_billboard_color(s[-2], s[-5], s[-4], s[-3])
            end
        end
        self.pos_y = self.pos_y - 100
        -- 7 frames in which it shrinks to an eighth. The counter goes on from above.
        while true do
            local still_shrinking = b2i(self.script_int_d < 18)
            self.script_int_d = self.script_int_d + 1
            if still_shrinking == 0 then
                break
            end
            self.scale_x = self.scale_x - 512
            self.scale_y = self.scale_y - 512
            self.scale_z = self.scale_z - 512
            self.rot_y = self.rot_y + 300
            s:wait(1)
        end
    end
    self:remove_self()
end
