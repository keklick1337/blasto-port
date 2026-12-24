-- Script BEACON (TAGGED) of the item COMMON in MATT.
-- A piece of the level that glows up and down until Blasto touches it (or touches it from farther off while diving).
-- It then uncovers its section of the map and stays dark. The shared value "BEACON" with its id remembers that.
-- script_int_a: 1 = used already. vector_a: its middle. object_a: who touched it.
script("BEACON", "TAGGED", function(self, s)
    local found, _
    s:reserve(1)
    found, self.script_int_a = self:get_surface_shared_value("BEACON", self.id)
    if found == 0 then
        self:create_surface_shared_value("BEACON", self.id, 0)
    elseif self.script_int_a ~= 0 then
        return s:jump(part.switch_off)
    end
    self:on_event(part.on_message_received, event.message_received, 1)
    s:set_script_name("main")
    while true do
        -- s[-1]: brightness, 0 to 255 and back in steps of 16.
        s[-1] = 0
        while s[-1] <= 255 do
            self:set_part_color(0, s[-1], s[-1], s[-1])
            s:wait(1)
            s[-1] = s[-1] + 16
        end
        _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
        while s[-1] > 0 do
            s[-1] = s[-1] - 16
            self:set_part_color(0, s[-1], s[-1], s[-1])
            s:wait(1)
        end
    end
end)

-- The beacon is used: notes it down, stops the glowing and stays dark grey.
function part.switch_off(self, s)
    self:set_surface_shared_value("BEACON", self.id, 1)
    self:remove_trigger(event.message_received)
    self:stop_script("main")
    -- From now on the messages are only taken and thrown away.
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    while true do
        -- Set again and again, probably because the polygons come back in their own colour when the level reloads them.
        self:set_part_color(0, 32, 32, 32)
        s:wait(25)
    end
end

-- Something happened to it. s[-6]: kind of the message, s[-5]: part, s[-4] to s[-2]: place, s[-1]: who did it.
function part.on_message_received(self, s)
    s:reserve(6)
    while true do
        local got
        got, s[-6], s[-5], s[-4], s[-3], s[-2], s[-1] = s:receive_message()
        if got == 0 then
            break
        end
        -- Kind 2 only says that the part of the level is there again.
        if s[-6] ~= 2 and self.script_int_a == 0 then
            self.object_a = s[-1]
            -- The player at the same height; under water (mode 4) 600 units up or down are near enough.
            if self.object_a == game.player and (i32(math.abs(i32(self.vector_a_y - self.object_a.pos_y))) < 20 or i32(math.abs(i32(self.vector_a_y - self.object_a.pos_y))) < 600 and game.movement_mode == 4) then
                game.reveal_map_section(self.id)
                self:spawn(part.switch_off)
            end
        end
    end
end
