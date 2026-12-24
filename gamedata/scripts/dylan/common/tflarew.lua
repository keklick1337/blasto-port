-- Script TFLAREW (TAGGED) of the item COMMON in DYLAN.
-- A white light that stands still. The lights of other colours (TFLAREB, TFLAREG ...) use its parts.
script("TFLAREW", "TAGGED", function(self, s)
    s:call(at("TFLAREW", "make_light"))
    game.set_billboard_color(self.billboards, 130, 130, 130)
end)

-- Makes the light in the middle of the marked part. The colour is set by who calls.
function part.make_light(self, s)
    -- s[-3], s[-2], s[-1]: the place, x, y, z
    s:reserve(3)
    self:on_event(part.on_message_received, event.message_received, 1)
    local _, center_x, center_y, center_z = self:get_part_center(0)
    s[-3] = center_x
    s[-2] = center_y
    s[-1] = center_z
    self.billboards = self:create_billboard(4, 0, 0, 0, 0) -- 4 = a flare
    game.set_billboard_size(self.billboards, 120)
    return s:ret(game.set_billboard_pos(self.billboards, s[-3], s[-2], s[-1]))
end

-- Takes all messages (touches, shots) and does nothing with them. Many scripts use this. s[-1]: type of the message.
function part.on_message_received(self, s)
    local received
    s:reserve(1)
    repeat
        received, s[-1] = s:receive_message()
    until received == 0
end
