-- Script splash1 (GLOBAL) of the item COMMON in MATT.
-- A drop of water that jumps out of a splash, falls back and makes rings there (splish). s[-11], s[-10], s[-9]: its
-- place. s[-8]: how many more drops there shall be. s[-7]: height of the water. s[-6], s[-5], s[-4]: its velocity, y
-- upwards. s[-3]: the billboard. s[-2] and s[-1] are not used.
script("splash1", "GLOBAL", function(self, s)
    s:reserve(11)
    s[-7] = s[-10]
    -- Each drop starts the next one.
    if s[-8] > 0 then
        self:spawn(at("splash1"), s[-11], s[-10], s[-9], s[-8] - 1)
    end
    local drop = self:create_billboard(29, s[-11], s[-10], s[-9], 0)
    s[-3] = drop
    if drop == 0 then
        return
    end
    game.set_billboard_color(s[-3], 32, 64, 88)
    local drop_size = i32(3 + game.random(2))
    game.set_billboard_size(s[-3], drop_size)
    -- Up to 15 to the sides and 50 to 99 up; 10 less in each frame.
    s[-6] = game.random(30) - 15
    s[-4] = game.random(30) - 15
    s[-5] = 50 + game.random(50)
    repeat
        s[-11] = s[-11] + s[-6]
        s[-10] = s[-10] - s[-5]
        s[-9] = s[-9] + s[-4]
        s[-5] = s[-5] - 10
        game.set_billboard_pos(s[-3], s[-11], s[-10], s[-9])
        s:wait(1)
    until s[-10] >= s[-7]
    game.destroy_billboard(s[-3])
    self:spawn(at("splish"), s[-11], s[-7], s[-9])
end)
