-- Script loopv (COMMON) of the item COMMON in BUZZ.
-- Runs on a group of things with a loop sound (FURNST) and lets only up to three members near the player sound, so that
-- they do not use up all voices. Once a second it chooses them anew.
-- Each member says in script_int_e, _f, _g: bank, sound and number of its loop.

-- s[-7], s[-6], s[-5]: squared distances of the three chosen members, s[-3], s[-2], s[-1]: their places in the group,
-- -1 = none yet. s[-4]: place of the member that is looked at. object_c: that member.
script("loopv", "COMMON", function(self, s)
    local member, _
    s:reserve(7)
    while true do
        s[-4] = 0
        s[-7] = 0
        s[-6] = 0
        s[-5] = 0
        s[-3] = -1
        s[-2] = -1
        s[-1] = -1
        -- First round: find the nearest three. A member that beats one of them takes its place, but the one it beats is
        -- dropped and not moved down. So the three are not always the nearest; the original does it like this.
        self.object_c = self.first_member
        while self.object_c ~= 0 do
            local first_free = s[-3] == -1
            s:hold(b2i(first_free))
            member = s:with(self.object_c)
            local distance_squared = member:get_player_distance_squared()
            _ = s:end_with()
            local place_free = s:take()
            if place_free | b2i(distance_squared < s[-7]) == 0 then
                local second_free = s[-2] == -1
                s:hold(b2i(second_free))
                member = s:with(self.object_c)
                distance_squared = member:get_player_distance_squared()
                _ = s:end_with()
                place_free = s:take()
                if place_free | b2i(distance_squared < s[-6]) == 0 then
                    local third_free = s[-1] == -1
                    s:hold(b2i(third_free))
                    member = s:with(self.object_c)
                    distance_squared = member:get_player_distance_squared()
                    _ = s:end_with()
                    place_free = s:take()
                    if place_free | b2i(distance_squared < s[-5]) ~= 0 then
                        -- third choice
                        s[-1] = s[-4]
                        member = s:with(self.object_c)
                        distance_squared = member:get_player_distance_squared()
                        _ = s:end_with()
                        s[-5] = distance_squared
                    end
                else
                    -- second choice
                    s[-2] = s[-4]
                    member = s:with(self.object_c)
                    distance_squared = member:get_player_distance_squared()
                    _ = s:end_with()
                    s[-6] = distance_squared
                end
            else
                -- first choice
                s[-3] = s[-4]
                member = s:with(self.object_c)
                distance_squared = member:get_player_distance_squared()
                _ = s:end_with()
                s[-7] = distance_squared
            end
            s[-4] = s[-4] + 1
            self.object_c = self.object_c.next_in_group
        end
        -- Second round: silence for all that were not chosen.
        s[-4] = 0
        self.object_c = self.first_member
        while self.object_c ~= 0 do
            if s[-4] ~= s[-3] and s[-4] ~= s[-2] and s[-4] ~= s[-1] then
                local loop_id = self.object_c.script_int_g
                member = s:with(self.object_c)
                member:stop_loop_sound(loop_id)
                _ = s:end_with()
            end
            s[-4] = s[-4] + 1
            self.object_c = self.object_c.next_in_group
        end
        -- Third round: the chosen ones start. The third is asked whether it sounds already, the other two are always
        -- started, which changes nothing at a loop that plays.
        s[-4] = 0
        self.object_c = self.first_member
        while self.object_c ~= 0 do
            local is_first_or_second = s[-4] == s[-3] or s[-4] == s[-2]
            local is_third = s[-4] == s[-1]
            local asked_loop_id = self.object_c.script_int_g
            s:hold(b2i(is_first_or_second))
            s:hold(b2i(is_third))
            member = s:with(self.object_c)
            local playing_sound = member:get_loop_sound(asked_loop_id)
            _ = s:end_with()
            local held_third = s:take()
            local held_first_or_second = s:take()
            if held_first_or_second | b2i(held_third ~= 0 and playing_sound == 0) ~= 0 then
                local bank = self.object_c.script_int_e
                local sound = self.object_c.script_int_f
                local new_loop_id = self.object_c.script_int_g
                member = s:with(self.object_c)
                member:start_loop_sound(bank, sound, new_loop_id)
                _ = s:end_with()
            end
            s[-4] = s[-4] + 1
            self.object_c = self.object_c.next_in_group
        end
        s:wait(30)
    end
end)
