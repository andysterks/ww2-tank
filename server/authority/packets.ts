// Sizes on the Windows wire, matching Simulation/Channel.h. The tank
// sample includes two extra floats for the driver's bow gun.
export const motionBytes = 36
export const footMotionBytes = 28
export const maxClientBytes = Math.max(motionBytes, footMotionBytes)
