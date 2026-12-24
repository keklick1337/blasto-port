-- Script health (OBJ) of the item COMMON in MATT.
-- Shows the health of a boss as a bar, as long as the boss is there: saucer, flying eye, robot policeman, evil Blasto.
-- s[-3]: the health at which the bar is empty (always 0), s[-2]: the health at which it is full, s[-1]: its length.
script("health", "OBJ", function(self, s)
    s:reserve(3)
    self:stop_script("health")
    s:set_script_name("health")
    s[-1] = s[-2] - s[-3]
    while true do
        game.show_boss_health(self.health - s[-3], s[-1])
        s:wait(1)
    end
end)
