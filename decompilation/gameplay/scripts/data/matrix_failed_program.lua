local E = require("enums")
return { source = "ROM 0x19A92", confidence = "confirmed",
    minimum_ic_code = E.MatrixProgramFailure.ALERT_IC_CODE_THRESHOLD,
    alert_state = E.MatrixAlertState.ACTIVE, permanent_loss_parity = E.MatrixCodeParity.EVEN }
