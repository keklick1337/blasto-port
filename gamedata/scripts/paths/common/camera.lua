-- Script CAMERA (TAGGED) of the item COMMON in PATHS.
-- A piece of level (DESERT1, FORT1, FORT5) that changes the camera when something happens to it. The number of the
-- touched part says how: its lower 5 bits are the mode of the camera (0 right, 1 follows, 2 left, 3 circles, ...),
-- the other three bits are the ticks after which the old mode comes back, 32 to 224; 0 = it stays.
script("CAMERA", "TAGGED", function(self, s)
    self:on_event(part.on_message_received, event.message_received)
end)

-- Takes one message and sets the camera. script_int_a: kind of the message, script_int_b: number of the part.
-- s[-1]: mode of the camera before.
function part.on_message_received(self, s)
    local got_message, _
    s:reserve(1)
    repeat
        got_message, self.script_int_a, self.script_int_b = s:receive_message()
        if got_message == 0 then
            self:on_event(part.on_message_received, event.message_received)
            return
        end
        game.debug_print_value("camera!!!", self.id)
    -- Always true. Meant was perhaps "kind 4 or 3" (touched as floor or as wall), so every message counts.
    until b2i(self.script_int_a == 4) | 3 ~= 0
    _ = game.get_game()
    self.object_a = game.camera
    s[-1] = self.object_a.script_short_a -- of the camera: its mode
    self.object_a.script_short_a = self.script_int_b & 31
    self.script_int_b = self.script_int_b & 224
    self:on_event(part.on_message_received, event.message_received)
    if self.script_int_b > 0 then
        s:wait(self.script_int_b)
        self.object_a.script_short_a = s[-1]
    end
    if self.script_int_b == 0 then
        s:wait(120) -- without effect, nothing comes behind it
    end
end
