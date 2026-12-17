local E = require("enums")
local Art = require("data.matrix_persona_frames")
local P, A, S, Pose = E.MatrixProgramId, E.MatrixPersonaAsset, E.MatrixProgramStatus, E.MatrixPersonaPose
local attack_steps = { { frame = 1, asset = A.ATTACK_STEP_1, pose = Pose.ATTACK_STEP_1 }, { frame = 5, asset = A.ATTACK_STEP_2, pose = Pose.ATTACK_STEP_2 },
    { frame = 10, asset = A.ATTACK_STEP_3, pose = Pose.ATTACK_STEP_3 }, { frame = 15, asset = A.ATTACK_STEP_2, pose = Pose.ATTACK_STEP_2 }, { frame = 17, asset = A.ATTACK_STEP_3, pose = Pose.ATTACK_STEP_3 }, { frame = 65, asset = A.COMBAT_BACK, pose = Pose.COMBAT_BACK } }
local arms = { { frame = 1, asset = A.BOTH_ARMS_INITIAL, pose = Pose.BOTH_ARMS }, { frame = 5, asset = A.BOTH_ARMS_RAISED }, { frame = 67, asset = A.BOTH_ARMS_INITIAL }, { frame = 71, asset = A.COMBAT_BACK, pose = Pose.COMBAT_BACK } }
return {
    source = "ROM GPGX t_atk1/t_pslow/t_pmedic/t_pdecep, spec section 4.1..4.4", confidence = "confirmed",
    defense_shuriken = "129,121;135,109;135,108;136,106;140,112;140,111;141,109;142,108;142,106;143,104;143,103;144,101;145,99;145,98;146,96;147,95;147,93;149,94;149,93;150,91;151,89;151,88;152,86;153,85;153,83;154,81;154,80;155,78", [P.ATTACK] = { name = "attack", result_frame = 63, end_frame = 72, status = S.ATTACKING, poses = attack_steps,
        beam_first = 17, beam_last = 63, beam_ticks = 4, beam_effect_base = 3, beam_frames = { 0, 1, 2, 3, 2, 1 }, burst_first = 64, burst_last = 71 }, -- t_atk1 f64 retains beam; f65 starts burst.
    [P.SLOW] = { name = "slow_throw", result_frame = 76, end_frame = 86, status = S.ATTACKING,
        sample_first = 17, sample_pose = Pose.SLOW_THROW, samples = Art.slow, poses = { { frame = 1, asset = A.SLOW_STEP_1, pose = Pose.ATTACK_STEP_1 }, { frame = 5, asset = A.SLOW_STEP_2, pose = Pose.ATTACK_STEP_2 }, { frame = 10, asset = A.SLOW_STEP_3, pose = Pose.ATTACK_STEP_3 }, { frame = 15, asset = A.SLOW_STEP_2, pose = Pose.ATTACK_STEP_2 }, { frame = 77, asset = A.COMBAT_BACK, pose = Pose.COMBAT_BACK } }, burst_first = 78, burst_last = 85 },
    [P.MEDIC] = { name = "medic_glow", result_frame = 65, end_frame = 72, status = S.RUNNING, sample_first = 1, samples = Art.medic, poses = arms },
    [P.DECEPTION] = { name = "deception_arms", result_frame = 107, end_frame = 108, status = S.MASKING, poses = arms, immune_frame = 2 },
    -- TODO(rom-capture): distinct named entries retain the shared authored timing until captured.
    [P.DEGRADE] = { name = "degrade", result_frame = 63, end_frame = 64, status = S.ATTACKING, poses = attack_steps },
    [P.REBOUND] = { name = "rebound", result_frame = 63, end_frame = 64, status = S.RUNNING, poses = arms },
    [P.SHIELD] = { name = "shield", result_frame = 63, end_frame = 64, status = S.RUNNING, poses = arms },
    [P.SMOKE] = { name = "smoke", result_frame = 63, end_frame = 64, status = S.RUNNING, poses = arms },
    [P.MIRRORS] = { name = "mirrors", result_frame = 63, end_frame = 64, status = S.RUNNING, poses = arms },
    [P.SLEAZE] = { name = "sleaze", result_frame = 120, end_frame = 121, status = S.MASKING, poses = arms },
    [P.RELOCATE] = { name = "relocate", result_frame = 85, end_frame = 86, status = S.MASKING, poses = arms },
    [P.ANALYZE] = { name = "analyze", result_frame = 60, end_frame = 61, status = S.SCANNING, poses = arms, use_existing_analyze_art = true },
}
