-- Script TLTEUP (TAGGED) of the item COMMON in DYLAN.
-- A lamp that is lit while the switch with its id is off: 4 blue, 5 red, 6 yellow, 7 green. The pillar TELPILR waits
-- for the same four switches. No level of the disc has one.
script("TLTEUP", "TAGGED", function(self, s)
    local _
    self:on_event(part.on_message_received, event.message_received)
    -- vector_a: the middle of the marked part
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    self.billboards = self:create_billboard(4, self.vector_a_x, self.vector_a_y, self.vector_a_z, 0)
    game.set_billboard_size(self.billboards, 80)
    self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
    local switch_number = self.id
    if switch_number ~= 5 then
        if switch_number ~= 6 then
            if switch_number ~= 7 then
                if switch_number == 4 then
                    game.set_billboard_color(self.billboards, 30, 30, 80)
                end
            else
                game.set_billboard_color(self.billboards, 30, 80, 30)
            end
        else
            game.set_billboard_color(self.billboards, 80, 80, 30)
        end
    else
        game.set_billboard_color(self.billboards, 80, 30, 30)
    end
    self.active = 0
    s:call(part.on_shared_value_changed)
end)

-- Lamp on or off. Runs at the beginning and whenever a shared value has changed. s[-1]: value of the switch.
function part.on_shared_value_changed(self, s)
    local answer
    s:reserve(1)
    answer, s[-1] = self:get_surface_shared_value("SWITCH", self.id)
    if answer ~= 0 then
        if s[-1] == 0 then
            answer = game.set_billboards_hidden(0, self.billboards)
        else
            answer = game.set_billboards_hidden(1, self.billboards)
        end
    end
    return s:ret(answer)
end

-- Takes all messages and puts the light in its place again: the piece of the level may have been loaded anew.
-- s[-1]: type of the message.
function part.on_message_received(self, s)
    local received, _
    s:reserve(1)
    repeat
        received, s[-1] = s:receive_message()
    until received == 0
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    game.set_billboard_pos(self.billboards, self.vector_a_x, self.vector_a_y, self.vector_a_z)
    self:on_event(part.on_message_received, event.message_received)
end
