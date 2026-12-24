-- Script rotcw (OBJ) of the item SPIRE1 in MATT.
-- A shot hit another part than 0 of a spinning rock: turns it clockwise, the stronger the shot the faster.
-- s[-2]: damage of the shot, s[-1]: the push for rockRot, 2 and another 2 for each 256 of damage.
script("rotcw", "OBJ", function(self, s)
    s:reserve(2)
    s[-1] = 2 * (1 + sar(s[-2], 8))
    self:spawn("rockRot", -s[-1])
end)
