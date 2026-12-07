local E = require("enums")
return {
    source = "ROM action pattern bank 0xDAAB8; GPGX t_kdmg sprite captures",
    confidence = "confirmed",
    flash = {
        {}, -- f697: no projectile sprite
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 156, y = 74, flip_x = false }, -- f698
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 156, y = 74, flip_x = false }, -- f699
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 149, y = 74, flip_x = true }, -- f700
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 149, y = 74, flip_x = true }, -- f701
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 156, y = 75, flip_x = false }, -- f702
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 157, y = 75, flip_x = false }, -- f703
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 151, y = 75, flip_x = true }, -- f704
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 152, y = 75, flip_x = true }, -- f705
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 159, y = 73, flip_x = false }, -- f706
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 159, y = 73, flip_x = false }, -- f707
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 152, y = 73, flip_x = true }, -- f708
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 152, y = 73, flip_x = true }, -- f709
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 159, y = 74, flip_x = false }, -- f710
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 160, y = 74, flip_x = false }, -- f711
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 154, y = 74, flip_x = true }, -- f712
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 155, y = 74, flip_x = true }, -- f713
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 162, y = 72, flip_x = false }, -- f714
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 162, y = 72, flip_x = false }, -- f715
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 155, y = 72, flip_x = true }, -- f716
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 155, y = 72, flip_x = true }, -- f717
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 162, y = 73, flip_x = false }, -- f718
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 163, y = 73, flip_x = false }, -- f719
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 157, y = 73, flip_x = true }, -- f720
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 158, y = 73, flip_x = true }, -- f721
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 165, y = 71, flip_x = false }, -- f722
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 165, y = 71, flip_x = false }, -- f723
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 158, y = 71, flip_x = true }, -- f724
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 158, y = 71, flip_x = true }, -- f725
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 165, y = 72, flip_x = false }, -- f726
    },
    projectile = {
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 166, y = 72, flip_x = false }, -- f727
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 156, y = 66, flip_x = true }, -- f728
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 156, y = 68, flip_x = true }, -- f729
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 161, y = 72, flip_x = false }, -- f730
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 160, y = 73, flip_x = false }, -- f731
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 162, y = 75, flip_x = true }, -- f732
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 162, y = 77, flip_x = true }, -- f733
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 158, y = 76, flip_x = false }, -- f734
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 158, y = 78, flip_x = false }, -- f735
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 153, y = 79, flip_x = true }, -- f736
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 153, y = 81, flip_x = true }, -- f737
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 158, y = 85, flip_x = false }, -- f738
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 157, y = 86, flip_x = false }, -- f739
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 159, y = 88, flip_x = true }, -- f740
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 159, y = 90, flip_x = true }, -- f741
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 155, y = 89, flip_x = false }, -- f742
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 158, y = 95, flip_x = false }, -- f743
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 155, y = 96, flip_x = true }, -- f744
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 155, y = 98, flip_x = true }, -- f745
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 155, y = 98, flip_x = false }, -- f746
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 154, y = 99, flip_x = false }, -- f747
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 148, y = 101, flip_x = true }, -- f748
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 148, y = 103, flip_x = true }, -- f749
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 155, y = 106, flip_x = false }, -- f750
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 155, y = 108, flip_x = false }, -- f751
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 152, y = 109, flip_x = true }, -- f752
        { sprite = E.MatrixIcAttackSprite.SMALL, x = 152, y = 111, flip_x = true }, -- f753
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 152, y = 111, flip_x = false }, -- f754
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 151, y = 112, flip_x = false }, -- f755
        { sprite = E.MatrixIcAttackSprite.LARGE, x = 145, y = 114, flip_x = true }, -- f756
    },
    impact = { sprite = E.MatrixIcAttackSprite.LARGE, x = 145, y = 116,
               flip_x = true }, -- GPGX f757
}
