-- Script homeiny (OBJ) of the item COMMON in PATHS.
-- Sets the height a flying enemy hovers at (script_int_a): 500 above the player while it attacks, 500 above its own
-- place while it idles (script_short_a = 1). No script starts it; hoverfl is used instead.
script("homeiny", "OBJ", function(self, s)
    while true do
        if self.script_short_a ~= 1 then
            self.script_int_a = game.get_player_y() - 500
        else
            self.script_int_a = self.home_pos_y - 500
        end
        s:wait(1)
    end
end)
