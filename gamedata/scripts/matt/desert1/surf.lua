-- Script SURF (TAGGED) of the item DESERT1 in MATT.
-- The surface of a lake of lava: every 70 ticks another of its 16 parts begins to glow and fades again.
-- vector_a: the last three parts, x = the newest. s[-1]: the part chosen.
script("SURF", "TAGGED", function(self, s)
    s:reserve(1)
    -- Throws away the messages the surface gets when somebody touches or hits it.
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    while true do
        -- A random part, but none of the last three: goes on to the next one until that is so.
        s[-1] = game.random(16)
        while s[-1] == self.vector_a_x or s[-1] == self.vector_a_y or s[-1] == self.vector_a_z do
            s[-1] = s[-1] + 1
            s[-1] = s[-1] & 15
        end
        self.vector_a_z = self.vector_a_y
        self.vector_a_y = self.vector_a_x
        self.vector_a_x = s[-1]
        self:spawn(part.glow, s[-1])
        s:wait(70)
    end
end)

-- Lets one part glow up and fade again, in 64 ticks. s[-2]: the part, s[-1]: brightness, 0 to 128.
function part.glow(self, s)
    s:reserve(2)
    s[-1] = 0
    while s[-1] < 128 do
        self:animate_liquid_surface(s[-2], s[-1])
        s[-1] = s[-1] + 2
        s:wait(1)
    end
end
