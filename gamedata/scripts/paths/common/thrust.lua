-- Script thrust (OBJ) of the item COMMON in PATHS.
-- Keeps an actor about 2500 from the player by pushing it forwards or backwards. Nothing in the game starts it.
script("thrust", "OBJ", function(self, s)
    -- s[-1]: how much the speed grows every second tick.
    s:reserve(1)
    while true do
        -- 2500 squared.
        if 6250000 >= self.player_distance_squared then
            self:add_velocity_along(0, 0, -s[-1])
        else
            self:add_velocity_along(0, 0, s[-1])
        end
        s:wait(2)
    end
end)
