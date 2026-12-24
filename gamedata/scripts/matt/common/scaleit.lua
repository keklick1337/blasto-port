-- Script scaleIt (GLOBAL) of the item COMMON in MATT.
-- Lets a billboard grow or shrink until it is gone. s[-3]: the billboard. s[-2]: change of the size per frame, negative
-- to shrink. s[-1]: its size.
script("scaleIt", "GLOBAL", function(self, s)
    s:reserve(3)
    s[-1] = game.get_billboard_size(s[-3])
    while s[-1] > 0 do
        -- Its animation is over, or somebody else has removed it.
        if game.is_billboard_ended(s[-3]) ~= 0 then
            return
        end
        game.set_billboard_size(s[-3], s[-1])
        s[-1] = s[-1] + s[-2]
        s:wait(1)
    end
    game.destroy_billboard(s[-3])
end)
