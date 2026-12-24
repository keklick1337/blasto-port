-- Script BUTTON (TAGGED) of the item COMMON in MATT.
-- A switch on a wall that the player presses with the use button. It puts the shared value "SWITCH" with its id to 1:
-- doors, force fields and platforms with that number wait for it. A red light blinks on it until it is used.
-- script_int_a: 1 = pressed. script_int_b: 0 = the picture changes when it is pressed; it is 0 for all switches.
-- billboards: the light. vector_a: the middle of the switch.
script("BUTTON", "TAGGED", function(self, s)
    self.script_int_b = 0
    return s:jump(part.make_red_light)
end)

-- Goes on here, also from other switches: makes the light.
function part.make_red_light(self, s)
    self.billboards = self:create_billboard(4, 0, 0, 0, 0)
    game.set_billboard_size(self.billboards, 80)
    game.set_billboard_color(self.billboards, 160, 40, 40)
    return s:jump(part.begin_waiting)
end

-- Goes on here, also from other switches with a light of their own: reads whether it was pressed before and waits for
-- the player if not.
function part.begin_waiting(self, s)
    local found
    found, self.script_int_a = self:get_surface_shared_value("SWITCH", self.id)
    if found == 0 then
        self.script_int_a = 0
        self:create_surface_shared_value("SWITCH", self.id, 0)
    end
    s:call(part.show_state)
    if self.script_int_a == 0 then
        self:on_event(part.on_message_received, event.message_received)
    else
        -- Pressed for good: messages are only taken and thrown away.
        self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    end
end

-- Runs beside the rest while the switch is not pressed: the light blinks, 10 frames on and 10 off.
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
function part.stop_blinking(self, s)
    self:stop_script("flashit")
    game.set_billboards_hidden(1, self.billboards)
end

-- Something happened to the switch. s[-2]: kind of the message, s[-1]: number of the part.
function part.on_message_received(self, s)
    local _
    s:reserve(2)
    repeat
        local got
        got, s[-2], s[-1] = s:receive_message()
        if got == 0 then
            self:on_event(part.on_message_received, event.message_received)
            return
        end
        -- 2: this piece of the level was loaded again, so its picture has to be set again.
        if s[-2] == 2 then
            s:call(part.show_state)
        end
    -- -1: the player uses it. Everything else, as shots and touches, does nothing.
    until s[-2] == -1
    game.play_sound_at("amfx", 1, self.vector_a_x, self.vector_a_y, self.vector_a_z)
    _, self.script_int_a = self:get_surface_shared_value("SWITCH", self.id)
    self.script_int_a = 1
    self:set_surface_shared_value("SWITCH", self.id, 1)
    s:call(part.show_state)
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
end

-- Subroutine: shows whether the switch is pressed. The picture holds both states side by side; 2048 is half its width.
function part.show_state(self, s)
    local _
    if self.script_int_a == 0 then
        if self.script_int_b == 0 then
            self:scroll_part_texture(0, "", 2048, 0, 4096, 4096)
        end
        self:spawn(part.flashit)
    else
        if self.script_int_b == 0 then
            self:scroll_part_texture(0, "", 0, 0, 4096, 4096)
        end
        self:spawn(part.stop_blinking)
    end
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    game.set_billboard_pos(self.billboards, self.vector_a_x, self.vector_a_y, self.vector_a_z)
    -- Asleep until its piece of the level is loaded again: message 2 then wakes it.
    self.active = 0
    return s:ret(0)
end
