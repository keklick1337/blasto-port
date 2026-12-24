-- Script dumbabe (OBJ) of the item BABES in DYLAN.
-- An invisible actor for each babe model of the gallery. "loadbab" makes it in its first round; an actor that uses the
-- model is also how "babview" sees that the last model is there.
script("dumbabe", "OBJ", function(self, s)
    self.hidden = 1
end)
