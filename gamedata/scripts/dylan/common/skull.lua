-- Script skull (OBJ) of the item COMMON in DYLAN.
-- The skull that grows before the camera while the picture goes dark, when the player has lost a life (makskul). After
-- that he begins anew, if a life or a continue is left.
script("skull", "OBJ", function(self, s)
    self:spawn_sibling(part.say_line)
    self.screen_space = 1 -- placed before the camera, not in the world
    self.pos_x = 0
    self.pos_y = 0
    self.pos_z = 100
    self.rot_y = 0
    self.rot_z = 0
    self.rot_x = 0
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
    game.shadows_enabled = 0
    -- 100 ticks. white_flash darkens the picture in spite of its name, 64 is black.
    while self.scale_x < 3000 do
        s:wait(1)
        local scale = self.scale_z + 20
        self.scale_z = scale
        self.scale_y = scale
        self.scale_x = self.scale_x + 30
        game.white_flash = game.white_flash + 1
    end
    if game.lives > 0 or game.continues > 0 then
        self.object_a = game.player
        local player = s:with(self.object_a)
        player:spawn("newborn")
        local _ = s:end_with()
        -- Puts the player back to a safe place.
        game.end_game_over()
        game.shadows_enabled = 1
    end
    game.white_flash = 0
    self:remove_self()
end)

-- Blasto says a line about it. Tried again for up to 30 ticks while he cannot speak.
function part.say_line(self, s)
    -- s[-2]: tries, s[-1]: result, -1 = could not be said now
    s:reserve(2)
    s[-2] = 0
    while true do
        s[-1] = game.play_event_line(66, game.get_player_yaw())
        if s[-1] ~= -1 then
            break
        end
        s[-2] = s[-2] + 1
        if s[-2] >= 30 then
            break
        end
        s:wait(1)
    end
end
