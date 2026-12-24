-- Script splash (OBJ) of the item COMMON in MATT.
-- The splash when the player dives into the water; the game starts it on him.
-- s[-3], s[-2], s[-1]: a point 80 beside him.
script("splash", "OBJ", function(self, s)
    local _
    s:reserve(3)
    -- A tall and a small splash where he goes in.
    game.create_emitter(23, self.pos_x, self.water_y, self.pos_z, 32, 0)
    game.create_emitter(24, self.pos_x, self.water_y, self.pos_z, 16, 0)
    -- A wide one on one side ...
    s[-3] = 80
    s[-2] = 0
    s[-1] = 0
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
    game.create_emitter(25, s[-3], self.water_y, s[-1], 16, 0)
    -- ... and on the other.
    s[-3] = -80
    s[-2] = 0
    s[-1] = 0
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
    game.create_emitter(25, s[-3], self.water_y, s[-1], 16, 0)
    -- Four drops that fly up and fall back.
    local splash_x = self.pos_x
    local splash_y = self.water_y
    local splash_z = self.pos_z
    local game_object = s:with(game)
    game_object:spawn(at("splash1"), splash_x, splash_y, splash_z, 3)
    _ = s:end_with()
end)
