-- Script NOPRESS (TAGGED) of the item COMMON in DYLAN.
-- A secret switch that gives a bonus once. A blue light blinks on it until it is used. The id of the switch says which
-- bonus: 0, 1 kill the enemies around, 2 full health, 3 invisible, 4 big head, 5 back to the first weapons ...
script("NOPRESS", "TAGGED", function(self, s)
    -- Billboard 4 is a flare; show_state puts it on the switch.
    self.billboards = self:create_billboard(4, 0, 0, 0, 0)
    game.set_billboard_size(self.billboards, 80)
    game.set_billboard_color(self.billboards, 40, 40, 160)
    -- script_int_a: 1 when the switch has been used. The shared value keeps it while the player is elsewhere.
    local value_exists
    value_exists, self.script_int_a = self:get_surface_shared_value("NOPRESS", self.id)
    if value_exists == 0 then
        self.script_int_a = 0
        self:create_surface_shared_value("NOPRESS", self.id, 0)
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

-- The light goes out for good.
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
        -- -1: the player uses the switch.
        if s[-2] == -1 then
            _, self.script_int_a = self:get_surface_shared_value("NOPRESS", self.id)
            if self.script_int_a == 0 then
                self.script_int_a = 1
                self:set_surface_shared_value("NOPRESS", self.id, 1)
                s:call(part.show_state)
                -- In SPIRE1 (level 15) every such switch is number 6: it sets level flag 180.
                if self.level.level_id ~= 15 then
                    self:use_bonus_switch(self.id)
                else
                    self:use_bonus_switch(6)
                end
            end
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end

-- Shows whether the switch has been used: the one or the other half of its texture (2048 = half its width), the light
-- on or off. Also puts the light in its place, vector_a.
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
