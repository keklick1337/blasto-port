-- Script ENDLEV (TAGGED) of the item COMMON in DYLAN.
-- A piece of floor that ends the level when the player is on it. Its id says where he goes: the number of the level
-- and, from bit 6 on, of the start in it, plus one (ENDLEV#2 leads to level 1, SPORT2).
script("ENDLEV", "TAGGED", function(self, s)
    self:on_event(part.on_message_received, event.message_received, 1)
end)

-- Messages of the floor. s[-1]: the type, 4 = someone is on it.
function part.on_message_received(self, s)
    s:reserve(1)
    while true do
        local received
        received, s[-1] = s:receive_message()
        if received == 0 then
            break
        end
        if s[-1] == 4 then
            -- script_int_a counts these messages, one a tick. The twelfth ends the level; the count is not set back
            -- when the player leaves the floor before.
            local stood_long_enough = b2i(self.script_int_a > 10)
            self.script_int_a = self.script_int_a + 1
            if stood_long_enough ~= 0 then
                game.debug_print("new level", self.id)
                self.object_a = game.player
                if self.object_a.jetpack ~= 0 then
                    local _ = s:with(self.object_a)
                    s:call(part.switch_off_jetpack)
                    _ = s.subject
                    _ = s:end_with()
                end
                self.script_int_a = 0
                s:wait(20)
                -- Out of SPORT2 by ENDLEV#9, the hidden way to DESRTANT: noted for the script chiklet.
                if self.level.level_id == 1 and self.id == 9 then
                    game.set_cheat_flags(2048)
                end
                -- Out of DESRTANT to FORT1 (level 17), the second hidden way.
                if self.level.level_id == 8 and self.id & 63 == 18 then
                    game.set_cheat_flags(4096)
                end
                game.next_level = self.id - 1
            end
        end
    end
end

-- Runs with the player as the subject: event 30 (deflected) switches his jetpack off.
function part.switch_off_jetpack(self, s)
    local player = s.subject
    local jetpack = s:with(player.jetpack)
    jetpack:raise_event(30)
    local _ = s:end_with()
    return s:ret(30)
end
