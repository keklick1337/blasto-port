-- Script SWITCH (TAGGED) of the item COMMON in DYLAN.
-- A switch that can be turned on and off again. A red light blinks on it while it is off. No level of the disc has one:
-- they use BUTTON, which stays on.
script("SWITCH", "TAGGED", function(self, s)
    -- Billboard 4 is a flare; show_state puts it on the switch.
    self.billboards = self:create_billboard(4, 0, 0, 0, 0)
    game.set_billboard_size(self.billboards, 80)
    game.set_billboard_color(self.billboards, 160, 40, 40)
    -- script_int_a: 1 = on. Doors and platforms look at the shared value SWITCH with the id of the switch.
    local value_exists
    value_exists, self.script_int_a = self:get_surface_shared_value("SWITCH", self.id)
    if value_exists == 0 then
        self.script_int_a = 0
        self:create_surface_shared_value("SWITCH", self.id, 0)
    end
    s:call(part.show_state)
    self:on_event(part.on_message_received, event.message_received)
end)

-- The light blinks, 10 ticks on and 10 off.
function part.flashit(self, s)
    self:stop_script("flashit")
    s:set_script_name("flashit")
    while true do
        game.set_billboards_hidden(0, self.billboards)
        s:wait(10)
        game.set_billboards_hidden(1, self.billboards)
        s:wait(10)
    end
end

-- The light goes out.
function part.light_off(self, s)
    self:stop_script("flashit")
    game.set_billboards_hidden(1, self.billboards)
end

-- s[-2]: type of the message, s[-1]: its first number, not used.
function part.on_message_received(self, s)
    local _
    s:reserve(2)
    while true do
        local received
        received, s[-2], s[-1] = s:receive_message()
        if received == 0 then
            break
        end
        -- 2: this piece of the level was loaded again.
        if s[-2] == 2 then
            s:call(part.show_state)
        end
        -- -1: the player uses the switch: from off to on or back.
        if s[-2] == -1 then
            game.play_sound_at("amfx", 0, self.vector_a_x, self.vector_a_y, self.vector_a_z)
            _, self.script_int_a = self:get_surface_shared_value("SWITCH", self.id)
            local new_state = b2i(self.script_int_a == 0)
            self.script_int_a = new_state
            self:set_surface_shared_value("SWITCH", self.id, new_state)
            s:call(part.show_state)
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end

-- Shows whether the switch is on: the one or the other half of its texture (2048 = half its width), the light on or
-- off. Also puts the light in its place, vector_a.
function part.show_state(self, s)
    local _
    if self.script_int_a == 0 then
        self:scroll_part_texture(0, "", 2048, 0, 4096, 4096)
        self:spawn(part.flashit)
    else
        self:scroll_part_texture(0, "", 0, 0, 4096, 4096)
        self:spawn(part.light_off)
    end
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    game.set_billboard_pos(self.billboards, self.vector_a_x, self.vector_a_y, self.vector_a_z)
    self.active = 0 -- asleep: asks for message 2 when the piece is loaded again
    return s:ret(0)
end
