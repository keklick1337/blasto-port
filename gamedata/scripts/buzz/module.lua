-- The script module BUZZ: its items and their scripts: name, kind, where the code was in the original (first
-- word, number of words), file, and the addresses at which its code begins and goes on, in the order of the
-- file. Saved games hold these addresses. A script with more or fewer waits than numbers gets new ones.
module{name = "BUZZ", items = {
    {name = "COMMON", scripts = {
        {"fortExp", "OBJ", 0, 1, "common/fortexp.lua", {0}},
        {"dmcom", "COMMON", 1, 70, "common/dmcom.lua", {1, 27, 37, 42, 13, 67}},
        {"DISCOD", "OBJ", 71, 54, "common/discod.lua", {71, 113, 121}},
        {"CNVSND", "OBJ", 125, 25, "common/cnvsnd.lua", {125}},
        {"loopv", "COMMON", 150, 161, "common/loopv.lua", {150, 309}},
        {"FURNST", "OBJ", 311, 34, "common/furnst.lua", {311}},
        {"SLINKO", "OBJ", 345, 15, "common/slinko.lua", {345, 358}},
        {"RANDBUB", "OBJ", 360, 40, "common/randbub.lua", {360}},
        {"WTFLSN", "OBJ", 400, 76, "common/wtflsn.lua", {400, 435, 455, 457, 460}},
        {"SLINKT", "TAGGED", 476, 15, "common/slinkt.lua", {476, 489}},
    }},
    {name = "SPIRE1", scripts = {
        {"COP", "OBJ", 0, 882, "spire1/cop.lua", {0, 4, 50, 69, 126, 128, 147, 154, 161, 183, 197, 200, 202, 230, 271, 273, 282, 292, 333, 339, 349, 361, 388, 392, 415, 431, 437, 481, 538, 571, 594, 754, 732, 745, 673, 709, 620, 758, 763, 800, 801, 802, 838, 880, 878, 881}},
    }},
    {name = "SPORT2", scripts = {
        {"COP", "OBJ", 0, 882, "sport2/cop.lua", {0, 4, 50, 69, 126, 128, 147, 154, 161, 183, 197, 200, 202, 230, 271, 273, 282, 292, 333, 339, 349, 361, 388, 392, 415, 431, 437, 481, 538, 571, 594, 754, 732, 745, 673, 709, 620, 758, 763, 800, 801, 802, 838, 880, 878, 881}},
    }},
}}
