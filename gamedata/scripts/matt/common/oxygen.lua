-- Script OXYGEN (OBJ) of the item COMMON in MATT.
-- A source of air under water (CITY3, DESRTSWM): when the player is nearer than 4000 it lets out small bubbles, and
-- after each four to six puffs of them a big one (BUBBLE) that he can breathe. script_short_a: puffs left.
script("OXYGEN", "OBJ", function(self, s)
    s:reserve(2)
    while true do
        if 16000000 >= self.player_distance_squared then
            self.script_short_a = 4 + game.random(3)
            while true do
                local puffs_left = self.script_short_a
                self.script_short_a = self.script_short_a - 1
                if puffs_left == 0 then
                    break
                end
                game.create_emitter(0, self.pos_x, self.pos_y, self.pos_z, 4, 0)
                -- Only the sound of a bubble.
                self:spawn_sibling("RANDBUB")
                s:wait(10)
            end
            game.create_emitter(0, self.pos_x, self.pos_y, self.pos_z, 8, 0)
            self:spawn_actor("", "BUBBLE")
        else
            s:wait(10)
        end
    end
end)
