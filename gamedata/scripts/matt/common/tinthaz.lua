-- Script TINTHAZ (TAGGED) of the item COMMON in MATT.
-- A flame jet like TSEQHAZ. The pattern 21845 has every second bit set (on, off, on ...), but TSEQHAZ writes the number
-- of the level over it before it looks. No level has one.
script("TINTHAZ", "TAGGED", function(self, s)
    self.script_int_a = 21845
    return s:jump(at("TSEQHAZ"))
end)
