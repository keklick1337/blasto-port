-- Script FRCFLD (TAGGED) of the item COMMON in MATT.
-- A force field across a passage. It throws back and hurts who touches it, until the switch with its id is pressed
-- (shared value "SWITCH"); then it is invisible and everybody can walk through.
-- script_int_a: 1 = switched off. script_int_d: the sound bank of the surroundings. object_a: who touched it.
script("FRCFLD", "TAGGED", function(self, s)
    local found, _
    s:reserve(1)
    self:claim_texture("FORCE")
    self:on_event(part.on_message_received, event.message_received, 1)
    -- s[-1]: state of the switch.
    found, s[-1] = self:get_surface_shared_value("SWITCH", self.id)
    if found == 0 then
        self:create_surface_shared_value("SWITCH", self.id, 0)
    end
    self.script_int_d = game.get_ambient_sound_bank()
    while true do
        _, s[-1] = self:get_surface_shared_value("SWITCH", self.id)
        if s[-1] ~= 0 then
            -- Done again every 10 frames, as the polygons may have been loaded anew meanwhile.
            self:set_part_solid(0, 0)
            self:set_part_color(0, 0, 0, 0)
            self.script_int_a = 1
        end
        s:wait(10)
    end
end)

-- Something touched the field or was shot at it. s[-6]: kind of the message, s[-5]: part, then the new billboard,
-- s[-4] to s[-2]: place, s[-1]: who.
function part.on_message_received(self, s)
    local _
    s:reserve(6)
    while true do
        local got
        got, s[-6], s[-5], s[-4], s[-3], s[-2], s[-1] = s:receive_message()
        if got == 0 then
            break
        end
        -- Kind 2 only says that this piece of the level was loaded again.
        if s[-6] ~= 2 and self.script_int_a == 0 then
            self.object_a = s[-1]
            if self.object_a.wall_triangle ~= 0 or self.object_a.ground_triangle ~= 0 then
                if self:signal_script("flicker") == 0 then
                    self:spawn(part.flicker)
                end
                -- Waves at the place of the touch, a crack and the hum of the field (2112: number of the loop).
                s[-5] = self:create_billboard(25, s[-4], s[-3], s[-2], 0)
                game.set_billboard_size(s[-5], 90)
                if self:get_attached_sound(2112) == 0 then
                    game.play_sound_at(self.script_int_d, 13, s[-4], s[-3], s[-2])
                end
                self:start_attached_sound(self.script_int_d, 12, 2112)
                self:move_attached_sound(2112, s[-4], s[-3], s[-2])
                self:spawn(part.zapsnd)
                -- The player and enemies (kind 2) are pushed away from that place.
                if self.object_a == game.player or self.object_a.collision_kind == 2 then
                    local touch_x = s[-4]
                    local touch_z = s[-2]
                    local victim = s:with(self.object_a)
                    victim:spawn(at("shokBak"), touch_x, touch_z)
                    _ = s:end_with()
                end
                -- Only the player is hurt, not while he climbs up a ledge (animation 34).
                if self.object_a == game.player and (game.controls_locked == 0 and self.object_a.anim_id ~= 34) then
                    if game.invulnerable == 0 then
                        local player = s:with(self.object_a)
                        player:damage_self(1500)
                        _ = s:end_with()
                        game.play_player_hurt_voice(1)
                        -- 0x1000002: touched something deadly, was hurt.
                        self.object_a.contact_flags = self.object_a.contact_flags | 16777218
                    end
                    if self.object_a.health > 0 then
                        -- Animation 14: stumbles.
                        local player = s:with(self.object_a)
                        player:set_anim(14)
                        _ = s:end_with()
                    end
                end
            end
        end
    end
end

-- Ends the hum half a second after the last touch: each touch starts this part anew.
function part.zapsnd(self, s)
    self:stop_script("zapsnd")
    s:set_script_name("zapsnd")
    s:wait(16)
    self:stop_attached_sound(2112)
end

-- The field flashes blue four times; a further touch (a signal) makes it begin again.
-- s[-4] to s[-2]: its own colour, s[-1]: counter.
function part.flicker(self, s)
    local _
    s:reserve(4)
    if self:signal_script("flicker") ~= 0 then
        return
    end
    s:set_script_name("flicker")
    s[-1] = 5
    _, s[-4], s[-3], s[-2] = self:get_part_color(0)
    while true do
        s[-1] = s[-1] - 1
        if s[-1] == 0 then
            break
        end
        self:set_part_color(0, 100, 100, 255)
        s:wait(1)
        self:set_part_color(0, s[-4], s[-3], s[-2])
        s:wait(1)
        if s:take_signal() ~= 0 then
            s[-1] = 5
        end
    end
end
