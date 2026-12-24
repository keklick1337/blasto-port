-- Script wpshoot (OBJ) of the item COMMON in PATHS.
-- The way to fight with param_a = 9 (DoChase) is empty: does nothing and hands back the result of before.
script("wpshoot", "OBJ", function(self, s)
    local previous_result = s.result
    return s:ret(previous_result)
end)
