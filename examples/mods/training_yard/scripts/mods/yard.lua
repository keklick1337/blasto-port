-- The scripts of the level YARD. A level of the game has one with its own name, kind LEVEL; it runs when the level
-- begins and loads what the level needs of the game's scripts.
script("YARD", "LEVEL", function(self, s)
    -- The policeman's script is in this part of the game.
    s:load_module_item("BUZZ", "SPORT2", 1)
end)

-- The lift: the node "object 00 LIFT script:YARDLIFT" of the level. It stands below, goes up, stands, comes down.
local HEIGHT = 5 * 256   -- 256 units are a metre
local SPEED = 24         -- units in a frame; there are 30 in a second
local WAIT = 60

script("YARDLIFT", "OBJ", function(self, s)
    s:reserve(2)         -- s[-1]: how far up it is; s[-2]: which way it goes. Local variables do not live through a wait
    s[-2] = SPEED
    while true do
        repeat
            s[-1] = s[-1] + s[-2]
            self.pos_y = self.pos_y - s[-2]   -- y grows downwards
            s:wait(1)
        until s[-1] <= 0 or s[-1] >= HEIGHT
        s[-2] = -s[-2]
        s:wait(WAIT)
    end
end)
