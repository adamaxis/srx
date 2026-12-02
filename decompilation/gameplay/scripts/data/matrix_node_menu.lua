-- ROM node-menu text for 0x54662, extracted from the US Genesis ROM.
-- 0x1664D8 holds six 10-byte records indexed by the node function byte
-- (FF1100+0): {long title stream, word last option index, long handler
-- table}. 0x54802 prints the stream with 0xC0DA at name-table $C418
-- (x=96, y=64); each 0x80 byte starts the next 8-pixel row at the same x,
-- and 0xFF ends it. The option labels are part of the same stream, so the
-- rows below keep the ROM padding and blank rows exactly; the host draws
-- row N at y = 64 + 8*N. The 0xC376 cursor starts at $C698 (row 5, x=96)
-- and 0xC3C6 doubles FFF0DC, so options are 16 pixels apart. 0x54816 then
-- prints the divider stream 0x166696 at $C596 (x=88, y=88).
return {
  divider = " [\\\\\\\\\\\\\\\\\\\\\\\\\\\\\\",  -- 0x166696
  streams = {
    [0] = {  -- 0x166514, last option 0
      " System Access",
      "     Node",
      "",
      "",
      "",
      "  Enter System",
    },
    [1] = {  -- 0x166544, last option 2
      "    Central",
      "Processing Unit",
      "",
      "",
      "",
      "  Go To Node",
      "",
      "  Cancel Alert",
      "",
      "  Crash System",
    },
    [2] = {  -- 0x16659C, last option 0
      " Sub-Processor",
      "     Unit",
      "",
      "",
      "",
      "  Leave Node",
    },
    [3] = {  -- 0x1665CA, last option 1
      " Input/Output",
      "     Port",
      "",
      "",
      "",
      "  Leave Node",
      "",
      "  Lockout",
    },
    [4] = {  -- 0x166642, last option 2
      "   Datastore",
      "",
      "",
      "",
      "",
      "   Leave Node",
      "",
      "   Transfer Data",
      "",
      "   Erase",
    },
    [5] = {  -- 0x166606, last option 1
      "  Slave Module",
      "",
      "",
      "",
      "",
      "   Leave Node",
      "",
      "   Turn Off Node",
    },
  },
}
