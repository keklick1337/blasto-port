-- Script stmrock (OBJ) of the item DESERT1 in MATT.
-- One of the rocks in the desert that jets of steam lift up and let fall again. STMROCK in COMMON loads this item and
-- starts it. STMDOWN and STMUP then take turns for ever.
script("stmrock", "OBJ", function(self, s)
    self:spawn("STMINIT")
    s:wait(1)
    self:spawn("STMDOWN")
end)
