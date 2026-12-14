// mOS — CoreHID (Swift, macOS 15): HIDUsage e as tabelas de uso do HID por página. Os nomes dos casos são os do
// CoreHID do SDK; os valores são os números da tabela de usos do HID (HID Usage Tables do USB-IF), conferidos contra o
// framework do macOS (só os números). HIDUsage compara e faz hash por (página, uso): .generic(1, 2) é igual a
// .genericDesktop(.mouse), como no macOS.

import Foundation

@available(macOS 15.0, *)
extension HIDUsage {
    public enum GenericDesktopUsage: UInt16, Sendable {
        case pointer = 0x0001
        case mouse = 0x0002
        case joystick = 0x0004
        case gamepad = 0x0005
        case keyboard = 0x0006
        case keypad = 0x0007
        case multiAxisController = 0x0008
        case tabletPCSystemControls = 0x0009
        case waterCoolingDevice = 0x000A
        case computerChassisDevice = 0x000B
        case wirelessRadioControls = 0x000C
        case portableDeviceControl = 0x000D
        case systemMultiAxisController = 0x000E
        case spatialController = 0x000F
        case assistiveControl = 0x0010
        case deviceDock = 0x0011
        case dockableDevice = 0x0012
        case callStateManagementControl = 0x0013
        case x = 0x0030
        case y = 0x0031
        case z = 0x0032
        case rx = 0x0033
        case ry = 0x0034
        case rz = 0x0035
        case slider = 0x0036
        case dial = 0x0037
        case wheel = 0x0038
        case hatSwitch = 0x0039
        case countedBuffer = 0x003A
        case byteCount = 0x003B
        case motionWakeup = 0x003C
        case start = 0x003D
        case select = 0x003E
        case vx = 0x0040
        case vy = 0x0041
        case vz = 0x0042
        case vbrx = 0x0043
        case vbry = 0x0044
        case vbrz = 0x0045
        case vno = 0x0046
        case featureNotification = 0x0047
        case resolutionMultiplier = 0x0048
        case qx = 0x0049
        case qy = 0x004A
        case qz = 0x004B
        case qw = 0x004C
        case systemControl = 0x0080
        case systemPowerDown = 0x0081
        case systemSleep = 0x0082
        case systemWakeUp = 0x0083
        case systemContextMenu = 0x0084
        case systemMainMenu = 0x0085
        case systemAppMenu = 0x0086
        case systemMenuHelp = 0x0087
        case systemMenuExit = 0x0088
        case systemMenuSelect = 0x0089
        case systemMenuRight = 0x008A
        case systemMenuLeft = 0x008B
        case systemMenuUp = 0x008C
        case systemMenuDown = 0x008D
        case systemColdRestart = 0x008E
        case systemWarmRestart = 0x008F
        case dPadUp = 0x0090
        case dPadDown = 0x0091
        case dPadRight = 0x0092
        case dPadLeft = 0x0093
        case indexTrigger = 0x0094
        case palmTrigger = 0x0095
        case thumbstick = 0x0096
        case systemFunctionShift = 0x0097
        case systemFunctionShiftLock = 0x0098
        case systemFunctionShiftLockIndicator = 0x0099
        case systemDismissNotification = 0x009A
        case systemDoNotDisturb = 0x009B
        case systemDock = 0x00A0
        case systemUndock = 0x00A1
        case systemSetup = 0x00A2
        case systemBreak = 0x00A3
        case systemDebuggerBreak = 0x00A4
        case applicationBreak = 0x00A5
        case applicationDebuggerBreak = 0x00A6
        case systemSpeakerMute = 0x00A7
        case systemHibernate = 0x00A8
        case systemMicrophoneMute = 0x00A9
        case systemDisplayInvert = 0x00B0
        case systemDisplayInternal = 0x00B1
        case systemDisplayExternal = 0x00B2
        case systemDisplayBoth = 0x00B3
        case systemDisplayDual = 0x00B4
        case systemDisplayToggleIntOrExtMode = 0x00B5
        case systemDisplaySwapPrimaryOrSecondary = 0x00B6
        case systemDisplayToggleLCDAutoscale = 0x00B7
        case sensorZone = 0x00C0
        case rpm = 0x00C1
        case coolantLevel = 0x00C2
        case coolantCriticalLevel = 0x00C3
        case coolantPump = 0x00C4
        case chassisEnclosure = 0x00C5
        case wirelessRadioButton = 0x00C6
        case wirelessRadioLED = 0x00C7
        case wirelessRadioSliderSwitch = 0x00C8
        case systemDisplayRotationLockButton = 0x00C9
        case systemDisplayRotationLockSliderSwitch = 0x00CA
        case controlEnable = 0x00CB
        case dockableDeviceUniqueID = 0x00D0
        case dockableDeviceVendorID = 0x00D1
        case dockableDevicePrimaryUsagePage = 0x00D2
        case dockableDevicePrimaryUsageID = 0x00D3
        case dockableDeviceDockingState = 0x00D4
        case dockableDeviceDisplayOcclusion = 0x00D5
        case dockableDeviceObjectType = 0x00D6
        case callActiveLED = 0x00E0
        case callMuteToggle = 0x00E1
        case callMuteLED = 0x00E2
        public static let page: UInt16 = 0x0001
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum SimulationControlsUsage: UInt16, Sendable {
        case flightSimulationDevice = 0x0001
        case automobileSimulationDevice = 0x0002
        case tankSimulationDevice = 0x0003
        case spaceshipSimulationDevice = 0x0004
        case submarineSimulationDevice = 0x0005
        case sailingSimulationDevice = 0x0006
        case motorcycleSimulationDevice = 0x0007
        case sportsSimulationDevice = 0x0008
        case airplaneSimulationDevice = 0x0009
        case helicopterSimulationDevice = 0x000A
        case magicCarpetSimulationDevice = 0x000B
        case bicycleSimulationDevice = 0x000C
        case flightControlStick = 0x0020
        case flightStick = 0x0021
        case cyclicControl = 0x0022
        case cyclicTrim = 0x0023
        case flightYoke = 0x0024
        case trackControl = 0x0025
        case aileron = 0x00B0
        case aileronTrim = 0x00B1
        case antiTorqueControl = 0x00B2
        case autopilotEnable = 0x00B3
        case chaffRelease = 0x00B4
        case collectiveControl = 0x00B5
        case diveBrake = 0x00B6
        case electronicCountermeasures = 0x00B7
        case elevator = 0x00B8
        case elevatorTrim = 0x00B9
        case rudder = 0x00BA
        case throttle = 0x00BB
        case flightCommunications = 0x00BC
        case flareRelease = 0x00BD
        case landingGear = 0x00BE
        case toeBrake = 0x00BF
        case trigger = 0x00C0
        case weaponsArm = 0x00C1
        case weaponsSelect = 0x00C2
        case wingFlaps = 0x00C3
        case accelerator = 0x00C4
        case brake = 0x00C5
        case clutch = 0x00C6
        case shifter = 0x00C7
        case steering = 0x00C8
        case turretDirection = 0x00C9
        case barrelElevation = 0x00CA
        case divePlane = 0x00CB
        case ballast = 0x00CC
        case bicycleCrank = 0x00CD
        case handleBars = 0x00CE
        case frontBrake = 0x00CF
        case rearBrake = 0x00D0
        public static let page: UInt16 = 0x0002
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum VRControlsUsage: UInt16, Sendable {
        case belt = 0x0001
        case bodySuit = 0x0002
        case flexor = 0x0003
        case glove = 0x0004
        case headTracker = 0x0005
        case headMountedDisplay = 0x0006
        case handTracker = 0x0007
        case oculometer = 0x0008
        case vest = 0x0009
        case animatronicDevice = 0x000A
        case stereoEnable = 0x0020
        case displayEnable = 0x0021
        public static let page: UInt16 = 0x0003
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum SportControlsUsage: UInt16, Sendable {
        case baseballBat = 0x0001
        case golfClub = 0x0002
        case rowingMachine = 0x0003
        case treadmill = 0x0004
        case oar = 0x0030
        case slope = 0x0031
        case rate = 0x0032
        case stickSpeed = 0x0033
        case stickFaceAngle = 0x0034
        case stickHeelOrToe = 0x0035
        case stickFollowThrough = 0x0036
        case stickTempo = 0x0037
        case stickType = 0x0038
        case stickHeight = 0x0039
        case putter = 0x0050
        case oneIron = 0x0051
        case twoIron = 0x0052
        case threeIron = 0x0053
        case fourIron = 0x0054
        case fiveIron = 0x0055
        case sixIron = 0x0056
        case sevenIron = 0x0057
        case eightIron = 0x0058
        case nineIron = 0x0059
        case tenIron = 0x005A
        case elevenIron = 0x005B
        case sandWedge = 0x005C
        case loftWedge = 0x005D
        case powerWedge = 0x005E
        case oneWood = 0x005F
        case threeWood = 0x0060
        case fiveWood = 0x0061
        case sevenWood = 0x0062
        case nineWood = 0x0063
        public static let page: UInt16 = 0x0004
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum GameControlsUsage: UInt16, Sendable {
        case gameController3D = 0x0001
        case pinballDevice = 0x0002
        case gunDevice = 0x0003
        case pointOfView = 0x0020
        case turnRightOrLeft = 0x0021
        case pitchForwardOrBackward = 0x0022
        case rollRightOrLeft = 0x0023
        case moveRightOrLeft = 0x0024
        case moveForwardOrBackward = 0x0025
        case moveUpOrDown = 0x0026
        case leanRightOrLeft = 0x0027
        case leanForwardOrBackward = 0x0028
        case heightOfPOV = 0x0029
        case flipper = 0x002A
        case secondaryFlipper = 0x002B
        case bump = 0x002C
        case newGame = 0x002D
        case shootBall = 0x002E
        case player = 0x002F
        case gunBolt = 0x0030
        case gunClip = 0x0031
        case gunSelector = 0x0032
        case gunSingleShot = 0x0033
        case gunBurst = 0x0034
        case gunAutomatic = 0x0035
        case gunSafety = 0x0036
        case gamepadFireOrJump = 0x0037
        case gamepadTrigger = 0x0039
        case formFittingGamepad = 0x003A
        public static let page: UInt16 = 0x0005
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum GenericDeviceControlsUsage: UInt16, Sendable {
        case backgroundOrNonuserControls = 0x0001
        case batteryStrength = 0x0020
        case wirelessChannel = 0x0021
        case wirelessID = 0x0022
        case discoverWirelessControl = 0x0023
        case securityCodeCharacterEntered = 0x0024
        case securityCodeCharacterErased = 0x0025
        case securityCodeCleared = 0x0026
        case sequenceID = 0x0027
        case sequenceIDReset = 0x0028
        case rfSignalStrength = 0x0029
        case softwareVersion = 0x002A
        case protocolVersion = 0x002B
        case hardwareVersion = 0x002C
        case major = 0x002D
        case minor = 0x002E
        case revision = 0x002F
        case handedness = 0x0030
        case eitherHand = 0x0031
        case leftHand = 0x0032
        case rightHand = 0x0033
        case bothHands = 0x0034
        case gripPoseOffset = 0x0040
        case pointerPoseOffset = 0x0041
        public static let page: UInt16 = 0x0006
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum KeyboardOrKeypadUsage: UInt16, Sendable {
        case errorRollOver = 0x0001
        case postFail = 0x0002
        case errorUndefined = 0x0003
        case keyboardA = 0x0004
        case keyboardB = 0x0005
        case keyboardC = 0x0006
        case keyboardD = 0x0007
        case keyboardE = 0x0008
        case keyboardF = 0x0009
        case keyboardG = 0x000A
        case keyboardH = 0x000B
        case keyboardI = 0x000C
        case keyboardJ = 0x000D
        case keyboardK = 0x000E
        case keyboardL = 0x000F
        case keyboardM = 0x0010
        case keyboardN = 0x0011
        case keyboardO = 0x0012
        case keyboardP = 0x0013
        case keyboardQ = 0x0014
        case keyboardR = 0x0015
        case keyboardS = 0x0016
        case keyboardT = 0x0017
        case keyboardU = 0x0018
        case keyboardV = 0x0019
        case keyboardW = 0x001A
        case keyboardX = 0x001B
        case keyboardY = 0x001C
        case keyboardZ = 0x001D
        case keyboard1AndBang = 0x001E
        case keyboard2AndAt = 0x001F
        case keyboard3AndHash = 0x0020
        case keyboard4AndDollar = 0x0021
        case keyboard5AndPercent = 0x0022
        case keyboard6AndCaret = 0x0023
        case keyboard7AndAmpersand = 0x0024
        case keyboard8AndStar = 0x0025
        case keyboard9AndLeftBracket = 0x0026
        case keyboard0AndRightBracket = 0x0027
        case keyboardReturnEnter = 0x0028
        case keyboardEscape = 0x0029
        case keyboardDelete = 0x002A
        case keyboardTab = 0x002B
        case keyboardSpacebar = 0x002C
        case keyboardDashAndUnderscore = 0x002D
        case keyboardEqualsAndPlus = 0x002E
        case keyboardLeftBrace = 0x002F
        case keyboardRightBrace = 0x0030
        case keyboardBackslashAndPipe = 0x0031
        case keyboardNonUSHashAndTilde = 0x0032
        case keyboardSemiColonAndColon = 0x0033
        case keyboardLeftAposAndDouble = 0x0034
        case keyboardGraveAccentAndTilde = 0x0035
        case keyboardCommaAndLessThan = 0x0036
        case keyboardPeriodAndGreaterThan = 0x0037
        case keyboardForwardSlashAndQuestionMark = 0x0038
        case keyboardCapsLock = 0x0039
        case keyboardF1 = 0x003A
        case keyboardF2 = 0x003B
        case keyboardF3 = 0x003C
        case keyboardF4 = 0x003D
        case keyboardF5 = 0x003E
        case keyboardF6 = 0x003F
        case keyboardF7 = 0x0040
        case keyboardF8 = 0x0041
        case keyboardF9 = 0x0042
        case keyboardF10 = 0x0043
        case keyboardF11 = 0x0044
        case keyboardF12 = 0x0045
        case keyboardPrintScreen = 0x0046
        case keyboardScrollLock = 0x0047
        case keyboardPause = 0x0048
        case keyboardInsert = 0x0049
        case keyboardHome = 0x004A
        case keyboardPageUp = 0x004B
        case keyboardDeleteForward = 0x004C
        case keyboardEnd = 0x004D
        case keyboardPageDown = 0x004E
        case keyboardRightArrow = 0x004F
        case keyboardLeftArrow = 0x0050
        case keyboardDownArrow = 0x0051
        case keyboardUpArrow = 0x0052
        case keypadNumLockAndClear = 0x0053
        case keypadForwardSlash = 0x0054
        case keypadStar = 0x0055
        case keypadDash = 0x0056
        case keypadPlus = 0x0057
        case keypadENTER = 0x0058
        case keypad1AndEnd = 0x0059
        case keypad2AndDownArrow = 0x005A
        case keypad3AndPageDn = 0x005B
        case keypad4AndLeftArrow = 0x005C
        case keypad5 = 0x005D
        case keypad6AndRightArrow = 0x005E
        case keypad7AndHome = 0x005F
        case keypad8AndUpArrow = 0x0060
        case keypad9AndPageUp = 0x0061
        case keypad0AndInsert = 0x0062
        case keypadPeriodAndDelete = 0x0063
        case keyboardNonUSBackslashAndPipe = 0x0064
        case keyboardApplication = 0x0065
        case keyboardPower = 0x0066
        case keypadEquals = 0x0067
        case keyboardF13 = 0x0068
        case keyboardF14 = 0x0069
        case keyboardF15 = 0x006A
        case keyboardF16 = 0x006B
        case keyboardF17 = 0x006C
        case keyboardF18 = 0x006D
        case keyboardF19 = 0x006E
        case keyboardF20 = 0x006F
        case keyboardF21 = 0x0070
        case keyboardF22 = 0x0071
        case keyboardF23 = 0x0072
        case keyboardF24 = 0x0073
        case keyboardExecute = 0x0074
        case keyboardHelp = 0x0075
        case keyboardMenu = 0x0076
        case keyboardSelect = 0x0077
        case keyboardStop = 0x0078
        case keyboardAgain = 0x0079
        case keyboardUndo = 0x007A
        case keyboardCut = 0x007B
        case keyboardCopy = 0x007C
        case keyboardPaste = 0x007D
        case keyboardFind = 0x007E
        case keyboardMute = 0x007F
        case keyboardVolumeUp = 0x0080
        case keyboardVolumeDown = 0x0081
        case keyboardLockingCapsLock = 0x0082
        case keyboardLockingNumLock = 0x0083
        case keyboardLockingScrollLock = 0x0084
        case keypadComma = 0x0085
        case keypadEqualSign = 0x0086
        case keyboardInternational1 = 0x0087
        case keyboardInternational2 = 0x0088
        case keyboardInternational3 = 0x0089
        case keyboardInternational4 = 0x008A
        case keyboardInternational5 = 0x008B
        case keyboardInternational6 = 0x008C
        case keyboardInternational7 = 0x008D
        case keyboardInternational8 = 0x008E
        case keyboardInternational9 = 0x008F
        case keyboardLANG1 = 0x0090
        case keyboardLANG2 = 0x0091
        case keyboardLANG3 = 0x0092
        case keyboardLANG4 = 0x0093
        case keyboardLANG5 = 0x0094
        case keyboardLANG6 = 0x0095
        case keyboardLANG7 = 0x0096
        case keyboardLANG8 = 0x0097
        case keyboardLANG9 = 0x0098
        case keyboardAlternateErase = 0x0099
        case keyboardSysReqAttention = 0x009A
        case keyboardCancel = 0x009B
        case keyboardClear = 0x009C
        case keyboardPrior = 0x009D
        case keyboardReturn = 0x009E
        case keyboardSeparator = 0x009F
        case keyboardOut = 0x00A0
        case keyboardOper = 0x00A1
        case keyboardClearAgain = 0x00A2
        case keyboardCrSelProps = 0x00A3
        case keyboardExSel = 0x00A4
        case keypadDouble0 = 0x00B0
        case keypadTriple0 = 0x00B1
        case thousandsSeparator = 0x00B2
        case decimalSeparator = 0x00B3
        case currencyUnit = 0x00B4
        case currencySubUnit = 0x00B5
        case keypadLeftBracket = 0x00B6
        case keypadRightBracket = 0x00B7
        case keypadLeftBrace = 0x00B8
        case keypadRightBrace = 0x00B9
        case keypadTab = 0x00BA
        case keypadBackspace = 0x00BB
        case keypadA = 0x00BC
        case keypadB = 0x00BD
        case keypadC = 0x00BE
        case keypadD = 0x00BF
        case keypadE = 0x00C0
        case keypadF = 0x00C1
        case keypadXOR = 0x00C2
        case keypadCaret = 0x00C3
        case keypadPercentage = 0x00C4
        case keypadLess = 0x00C5
        case keypadGreater = 0x00C6
        case keypadAmpersand = 0x00C7
        case keypadDoubleAmpersand = 0x00C8
        case keypadBar = 0x00C9
        case keypadDoubleBar = 0x00CA
        case keypadColon = 0x00CB
        case keypadHash = 0x00CC
        case keypadSpace = 0x00CD
        case keypadAt = 0x00CE
        case keypadBang = 0x00CF
        case keypadMemoryStore = 0x00D0
        case keypadMemoryRecall = 0x00D1
        case keypadMemoryClear = 0x00D2
        case keypadMemoryAdd = 0x00D3
        case keypadMemorySubtract = 0x00D4
        case keypadMemoryMultiply = 0x00D5
        case keypadMemoryDivide = 0x00D6
        case keypadPlusMinus = 0x00D7
        case keypadClear = 0x00D8
        case keypadClearEntry = 0x00D9
        case keypadBinary = 0x00DA
        case keypadOctal = 0x00DB
        case keypadDecimal = 0x00DC
        case keypadHexadecimal = 0x00DD
        case keyboardLeftControl = 0x00E0
        case keyboardLeftShift = 0x00E1
        case keyboardLeftAlt = 0x00E2
        case keyboardLeftGUI = 0x00E3
        case keyboardRightControl = 0x00E4
        case keyboardRightShift = 0x00E5
        case keyboardRightAlt = 0x00E6
        case keyboardRightGUI = 0x00E7
        public static let page: UInt16 = 0x0007
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum LEDUsage: UInt16, Sendable {
        case numLock = 0x0001
        case capsLock = 0x0002
        case scrollLock = 0x0003
        case compose = 0x0004
        case kana = 0x0005
        case power = 0x0006
        case shift = 0x0007
        case doNotDisturb = 0x0008
        case mute = 0x0009
        case toneEnable = 0x000A
        case highCutFilter = 0x000B
        case lowCutFilter = 0x000C
        case equalizerEnable = 0x000D
        case soundFieldOn = 0x000E
        case surroundOn = 0x000F
        case repeatTrack = 0x0010
        case stereo = 0x0011
        case samplingRateDetect = 0x0012
        case spinning = 0x0013
        case cav = 0x0014
        case clv = 0x0015
        case recordingFormatDetect = 0x0016
        case offHook = 0x0017
        case ring = 0x0018
        case messageWaiting = 0x0019
        case dataMode = 0x001A
        case batteryOperation = 0x001B
        case batteryOK = 0x001C
        case batteryLow = 0x001D
        case speaker = 0x001E
        case headset = 0x001F
        case hold = 0x0020
        case microphone = 0x0021
        case coverage = 0x0022
        case nightMode = 0x0023
        case sendCalls = 0x0024
        case callPickup = 0x0025
        case conference = 0x0026
        case standBy = 0x0027
        case cameraOn = 0x0028
        case cameraOff = 0x0029
        case onLine = 0x002A
        case offLine = 0x002B
        case busy = 0x002C
        case ready = 0x002D
        case paperOut = 0x002E
        case paperJam = 0x002F
        case remote = 0x0030
        case forward = 0x0031
        case reverse = 0x0032
        case stop = 0x0033
        case rewind = 0x0034
        case fastForward = 0x0035
        case play = 0x0036
        case pause = 0x0037
        case record = 0x0038
        case error = 0x0039
        case usageSelectedIndicator = 0x003A
        case usageInUseIndicator = 0x003B
        case usageMultiModeIndicator = 0x003C
        case indicatorOn = 0x003D
        case indicatorFlash = 0x003E
        case indicatorSlowBlink = 0x003F
        case indicatorFastBlink = 0x0040
        case indicatorOff = 0x0041
        case flashOnTime = 0x0042
        case slowBlinkOnTime = 0x0043
        case slowBlinkOffTime = 0x0044
        case fastBlinkOnTime = 0x0045
        case fastBlinkOffTime = 0x0046
        case usageIndicatorColor = 0x0047
        case indicatorRed = 0x0048
        case indicatorGreen = 0x0049
        case indicatorAmber = 0x004A
        case genericIndicator = 0x004B
        case systemSuspend = 0x004C
        case externalPowerConnected = 0x004D
        case indicatorBlue = 0x004E
        case indicatorOrange = 0x004F
        case goodStatus = 0x0050
        case warningStatus = 0x0051
        case rgbLED = 0x0052
        case redLEDChannel = 0x0053
        case blueLEDChannel = 0x0054
        case greenLEDChannel = 0x0055
        case ledIntensity = 0x0056
        case systemMicrophoneMute = 0x0057
        case playerIndicator = 0x0060
        case player1 = 0x0061
        case player2 = 0x0062
        case player3 = 0x0063
        case player4 = 0x0064
        case player5 = 0x0065
        case player6 = 0x0066
        case player7 = 0x0067
        case player8 = 0x0068
        public static let page: UInt16 = 0x0008
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum TelephonyDeviceUsage: UInt16, Sendable {
        case phone = 0x0001
        case answeringMachine = 0x0002
        case messageControls = 0x0003
        case handset = 0x0004
        case headset = 0x0005
        case telephonyKeyPad = 0x0006
        case programmableButton = 0x0007
        case hookSwitch = 0x0020
        case flash = 0x0021
        case feature = 0x0022
        case hold = 0x0023
        case redial = 0x0024
        case transfer = 0x0025
        case drop = 0x0026
        case park = 0x0027
        case forwardCalls = 0x0028
        case alternateFunction = 0x0029
        case line = 0x002A
        case speakerPhone = 0x002B
        case conference = 0x002C
        case ringEnable = 0x002D
        case ringSelect = 0x002E
        case phoneMute = 0x002F
        case callerID = 0x0030
        case send = 0x0031
        case speedDial = 0x0050
        case storeNumber = 0x0051
        case recallNumber = 0x0052
        case phoneDirectory = 0x0053
        case voiceMail = 0x0070
        case screenCalls = 0x0071
        case doNotDisturb = 0x0072
        case message = 0x0073
        case answerOnOrOff = 0x0074
        case insideDialTone = 0x0090
        case outsideDialTone = 0x0091
        case insideRingTone = 0x0092
        case outsideRingTone = 0x0093
        case priorityRingTone = 0x0094
        case insideRingback = 0x0095
        case priorityRingback = 0x0096
        case lineBusyTone = 0x0097
        case reorderTone = 0x0098
        case callWaitingTone = 0x0099
        case confirmationTone1 = 0x009A
        case confirmationTone2 = 0x009B
        case tonesOff = 0x009C
        case outsideRingback = 0x009D
        case ringer = 0x009E
        case phoneKey0 = 0x00B0
        case phoneKey1 = 0x00B1
        case phoneKey2 = 0x00B2
        case phoneKey3 = 0x00B3
        case phoneKey4 = 0x00B4
        case phoneKey5 = 0x00B5
        case phoneKey6 = 0x00B6
        case phoneKey7 = 0x00B7
        case phoneKey8 = 0x00B8
        case phoneKey9 = 0x00B9
        case phoneKeyStar = 0x00BA
        case phoneKeyPound = 0x00BB
        case phoneKeyA = 0x00BC
        case phoneKeyB = 0x00BD
        case phoneKeyC = 0x00BE
        case phoneKeyD = 0x00BF
        case phoneCallHistoryKey = 0x00C0
        case phoneCallerIDKey = 0x00C1
        case phoneSettingsKey = 0x00C2
        case hostControl = 0x00F0
        case hostAvailable = 0x00F1
        case hostCallActive = 0x00F2
        case activateHandsetAudio = 0x00F3
        case ringType = 0x00F4
        case reDialablePhoneNumber = 0x00F5
        case stopRingTone = 0x00F8
        case pstnRingTone = 0x00F9
        case hostRingTone = 0x00FA
        case alertSoundError = 0x00FB
        case alertSoundConfirm = 0x00FC
        case alertSoundNotification = 0x00FD
        case silentRing = 0x00FE
        case emailMessageWaiting = 0x0108
        case voicemailMessageWaiting = 0x0109
        case hostHold = 0x010A
        case incomingCallHistoryCount = 0x0110
        case outgoingCallHistoryCount = 0x0111
        case incomingCallHistory = 0x0112
        case outgoingCallHistory = 0x0113
        case phoneLocale = 0x0114
        case phoneTimeSecond = 0x0140
        case phoneTimeMinute = 0x0141
        case phoneTimeHour = 0x0142
        case phoneDateDay = 0x0143
        case phoneDateMonth = 0x0144
        case phoneDateYear = 0x0145
        case handsetNickname = 0x0146
        case addressBookID = 0x0147
        case callDuration = 0x014A
        case dualModePhone = 0x014B
        public static let page: UInt16 = 0x000B
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum ConsumerUsage: UInt16, Sendable {
        case consumerControl = 0x0001
        case numericKeyPad = 0x0002
        case programmableButtons = 0x0003
        case microphone = 0x0004
        case headphone = 0x0005
        case graphicEqualizer = 0x0006
        case plus10 = 0x0020
        case plus100 = 0x0021
        case amOrPM = 0x0022
        case power = 0x0030
        case reset = 0x0031
        case sleep = 0x0032
        case sleepAfter = 0x0033
        case sleepMode = 0x0034
        case illumination = 0x0035
        case functionButtons = 0x0036
        case menu = 0x0040
        case menuPick = 0x0041
        case menuUp = 0x0042
        case menuDown = 0x0043
        case menuLeft = 0x0044
        case menuRight = 0x0045
        case menuEscape = 0x0046
        case menuValueIncrease = 0x0047
        case menuValueDecrease = 0x0048
        case dataOnScreen = 0x0060
        case closedCaption = 0x0061
        case closedCaptionSelect = 0x0062
        case vcrOrTV = 0x0063
        case broadcastMode = 0x0064
        case snapshot = 0x0065
        case still = 0x0066
        case pictureInPictureToggle = 0x0067
        case pictureInPictureSwap = 0x0068
        case redMenuButton = 0x0069
        case greenMenuButton = 0x006A
        case blueMenuButton = 0x006B
        case yellowMenuButton = 0x006C
        case aspect = 0x006D
        case modeSelect3D = 0x006E
        case displayBrightnessIncrement = 0x006F
        case displayBrightnessDecrement = 0x0070
        case displayBrightness = 0x0071
        case displayBacklightToggle = 0x0072
        case displaySetBrightnessToMinimum = 0x0073
        case displaySetBrightnessToMaximum = 0x0074
        case displaySetAutoBrightness = 0x0075
        case cameraAccessEnabled = 0x0076
        case cameraAccessDisabled = 0x0077
        case cameraAccessToggle = 0x0078
        case keyboardBrightnessIncrement = 0x0079
        case keyboardBrightnessDecrement = 0x007A
        case keyboardBacklightSetLevel = 0x007B
        case keyboardBacklightOOC = 0x007C
        case keyboardBacklightSetMinimum = 0x007D
        case keyboardBacklightSetMaximum = 0x007E
        case keyboardBacklightAuto = 0x007F
        case selection = 0x0080
        case assignSelection = 0x0081
        case modeStep = 0x0082
        case recallLast = 0x0083
        case enterChannel = 0x0084
        case orderMovie = 0x0085
        case channel = 0x0086
        case mediaSelection = 0x0087
        case mediaSelectComputer = 0x0088
        case mediaSelectTV = 0x0089
        case mediaSelectWWW = 0x008A
        case mediaSelectDVD = 0x008B
        case mediaSelectTelephone = 0x008C
        case mediaSelectProgramGuide = 0x008D
        case mediaSelectVideoPhone = 0x008E
        case mediaSelectGames = 0x008F
        case mediaSelectMessages = 0x0090
        case mediaSelectCD = 0x0091
        case mediaSelectVCR = 0x0092
        case mediaSelectTuner = 0x0093
        case quit = 0x0094
        case help = 0x0095
        case mediaSelectTape = 0x0096
        case mediaSelectCable = 0x0097
        case mediaSelectSatellite = 0x0098
        case mediaSelectSecurity = 0x0099
        case mediaSelectHome = 0x009A
        case mediaSelectCall = 0x009B
        case channelIncrement = 0x009C
        case channelDecrement = 0x009D
        case mediaSelectSAP = 0x009E
        case vcrPlus = 0x00A0
        case once = 0x00A1
        case daily = 0x00A2
        case weekly = 0x00A3
        case monthly = 0x00A4
        case play = 0x00B0
        case pause = 0x00B1
        case record = 0x00B2
        case fastForward = 0x00B3
        case rewind = 0x00B4
        case scanNextTrack = 0x00B5
        case scanPreviousTrack = 0x00B6
        case stop = 0x00B7
        case eject = 0x00B8
        case randomPlay = 0x00B9
        case selectDisc = 0x00BA
        case enterDisc = 0x00BB
        case repeatTrack = 0x00BC
        case tracking = 0x00BD
        case trackNormal = 0x00BE
        case slowTracking = 0x00BF
        case frameForward = 0x00C0
        case frameBack = 0x00C1
        case mark = 0x00C2
        case clearMark = 0x00C3
        case repeatFromMark = 0x00C4
        case returnToMark = 0x00C5
        case searchMarkForward = 0x00C6
        case searchMarkBackwards = 0x00C7
        case counterReset = 0x00C8
        case showCounter = 0x00C9
        case trackingIncrement = 0x00CA
        case trackingDecrement = 0x00CB
        case stopOrEject = 0x00CC
        case playOrPause = 0x00CD
        case playOrSkip = 0x00CE
        case voiceCommand = 0x00CF
        case invokeCaptureInterface = 0x00D0
        case startOrStopGameRecording = 0x00D1
        case historicalGameCapture = 0x00D2
        case captureGameScreenshot = 0x00D3
        case showOrHideRecordingIndicator = 0x00D4
        case startOrStopMicrophoneCapture = 0x00D5
        case startOrStopCameraCapture = 0x00D6
        case startOrStopGameBroadcast = 0x00D7
        case startOrStopVoiceDictationSession = 0x00D8
        case invokeOrDismissEmojiPicker = 0x00D9
        case volume = 0x00E0
        case balance = 0x00E1
        case mute = 0x00E2
        case bass = 0x00E3
        case treble = 0x00E4
        case bassBoost = 0x00E5
        case surroundMode = 0x00E6
        case loudness = 0x00E7
        case mpx = 0x00E8
        case volumeIncrement = 0x00E9
        case volumeDecrement = 0x00EA
        case speedSelect = 0x00F0
        case playbackSpeed = 0x00F1
        case standardPlay = 0x00F2
        case longPlay = 0x00F3
        case extendedPlay = 0x00F4
        case slow = 0x00F5
        case fanEnable = 0x0100
        case fanSpeed = 0x0101
        case lightEnable = 0x0102
        case lightIlluminationLevel = 0x0103
        case climateControlEnable = 0x0104
        case roomTemperature = 0x0105
        case securityEnable = 0x0106
        case fireAlarm = 0x0107
        case policeAlarm = 0x0108
        case proximity = 0x0109
        case motion = 0x010A
        case duressAlarm = 0x010B
        case holdupAlarm = 0x010C
        case medicalAlarm = 0x010D
        case balanceRight = 0x0150
        case balanceLeft = 0x0151
        case bassIncrement = 0x0152
        case bassDecrement = 0x0153
        case trebleIncrement = 0x0154
        case trebleDecrement = 0x0155
        case speakerSystem = 0x0160
        case channelLeft = 0x0161
        case channelRight = 0x0162
        case channelCenter = 0x0163
        case channelFront = 0x0164
        case channelCenterFront = 0x0165
        case channelSide = 0x0166
        case channelSurround = 0x0167
        case channelLowFrequencyEnhancement = 0x0168
        case channelTop = 0x0169
        case channelUnknown = 0x016A
        case subChannel = 0x0170
        case subChannelIncrement = 0x0171
        case subChannelDecrement = 0x0172
        case alternateAudioIncrement = 0x0173
        case alternateAudioDecrement = 0x0174
        case applicationLaunchButtons = 0x0180
        case alLaunchButtonConfigurationTool = 0x0181
        case alProgrammableButtonConfiguration = 0x0182
        case alConsumerControlConfiguration = 0x0183
        case alWordProcessor = 0x0184
        case alTextEditor = 0x0185
        case alSpreadsheet = 0x0186
        case alGraphicsEditor = 0x0187
        case alPresentationApp = 0x0188
        case alDatabaseApp = 0x0189
        case alEmailReader = 0x018A
        case alNewsreader = 0x018B
        case alVoicemail = 0x018C
        case alContactsOrAddressBook = 0x018D
        case alCalendarOrSchedule = 0x018E
        case alTaskOrProjectManager = 0x018F
        case alLogOrJournalOrTimecard = 0x0190
        case alCheckbookOrFinance = 0x0191
        case alCalculator = 0x0192
        case alAVCaptureOrPlayback = 0x0193
        case alLocalMachineBrowser = 0x0194
        case alLANOrWANBrowser = 0x0195
        case alInternetBrowser = 0x0196
        case alRemoteNetworkingOrISPConnect = 0x0197
        case alNetworkConference = 0x0198
        case alNetworkChat = 0x0199
        case alTelephonyOrDialer = 0x019A
        case alLogon = 0x019B
        case alLogoff = 0x019C
        case alLogonOrLogoff = 0x019D
        case alTerminalLockOrScreensaver = 0x019E
        case alControlPanel = 0x019F
        case alCommandLineProcessorOrRun = 0x01A0
        case alProcessOrTaskManager = 0x01A1
        case alSelectTaskOrApplication = 0x01A2
        case alNextTaskOrApplication = 0x01A3
        case alPreviousTaskOrApplication = 0x01A4
        case alPreemptiveHaltTaskOrApplication = 0x01A5
        case alIntegratedHelpCenter = 0x01A6
        case alDocuments = 0x01A7
        case alThesaurus = 0x01A8
        case alDictionary = 0x01A9
        case alDesktop = 0x01AA
        case alSpellCheck = 0x01AB
        case alGrammarCheck = 0x01AC
        case alWirelessStatus = 0x01AD
        case alKeyboardLayout = 0x01AE
        case alVirusProtection = 0x01AF
        case alEncryption = 0x01B0
        case alScreenSaver = 0x01B1
        case alAlarms = 0x01B2
        case alClock = 0x01B3
        case alFileBrowser = 0x01B4
        case alPowerStatus = 0x01B5
        case alImageBrowser = 0x01B6
        case alAudioBrowser = 0x01B7
        case alMovieBrowser = 0x01B8
        case alDigitalRightsManager = 0x01B9
        case alDigitalWallet = 0x01BA
        case alInstantMessaging = 0x01BC
        case alOEMFeaturesOrTipsOrTutorialBrowser = 0x01BD
        case alOEMHelp = 0x01BE
        case alOnlineCommunity = 0x01BF
        case alEntertainmentContentBrowser = 0x01C0
        case alOnlineShoppingBrowser = 0x01C1
        case alSmartCardInformationOrHelp = 0x01C2
        case alMarketMonitorOrFinanceBrowser = 0x01C3
        case alCustomizedCorporateNewsBrowser = 0x01C4
        case alOnlineActivityBrowser = 0x01C5
        case alResearchOrSearchBrowser = 0x01C6
        case alAudioPlayer = 0x01C7
        case alMessageStatus = 0x01C8
        case alContactSync = 0x01C9
        case alNavigation = 0x01CA
        case alContextAwareDesktopAssistant = 0x01CB
        case genericGUIApplicationControls = 0x0200
        case acNew = 0x0201
        case acOpen = 0x0202
        case acClose = 0x0203
        case acExit = 0x0204
        case acMaximize = 0x0205
        case acMinimize = 0x0206
        case acSave = 0x0207
        case acPrint = 0x0208
        case acProperties = 0x0209
        case acUndo = 0x021A
        case acCopy = 0x021B
        case acCut = 0x021C
        case acPaste = 0x021D
        case acSelectAll = 0x021E
        case acFind = 0x021F
        case acFindAndReplace = 0x0220
        case acSearch = 0x0221
        case acGoTo = 0x0222
        case acHome = 0x0223
        case acBack = 0x0224
        case acForward = 0x0225
        case acStop = 0x0226
        case acRefresh = 0x0227
        case acPreviousLink = 0x0228
        case acNextLink = 0x0229
        case acBookmarks = 0x022A
        case acHistory = 0x022B
        case acSubscriptions = 0x022C
        case acZoomIn = 0x022D
        case acZoomOut = 0x022E
        case acZoom = 0x022F
        case acFullScreenView = 0x0230
        case acNormalView = 0x0231
        case acViewToggle = 0x0232
        case acScrollUp = 0x0233
        case acScrollDown = 0x0234
        case acScroll = 0x0235
        case acPanLeft = 0x0236
        case acPanRight = 0x0237
        case acPan = 0x0238
        case acNewWindow = 0x0239
        case acTileHorizontally = 0x023A
        case acTileVertically = 0x023B
        case acFormat = 0x023C
        case acEdit = 0x023D
        case acBold = 0x023E
        case acItalics = 0x023F
        case acUnderline = 0x0240
        case acStrikethrough = 0x0241
        case acSubscript = 0x0242
        case acSuperscript = 0x0243
        case acAllCaps = 0x0244
        case acRotate = 0x0245
        case acResize = 0x0246
        case acFlipHorizontal = 0x0247
        case acFlipVertical = 0x0248
        case acMirrorHorizontal = 0x0249
        case acMirrorVertical = 0x024A
        case acFontSelect = 0x024B
        case acFontColor = 0x024C
        case acFontSize = 0x024D
        case acJustifyLeft = 0x024E
        case acJustifyCenterH = 0x024F
        case acJustifyRight = 0x0250
        case acJustifyBlockH = 0x0251
        case acJustifyTop = 0x0252
        case acJustifyCenterV = 0x0253
        case acJustifyBottom = 0x0254
        case acJustifyBlockV = 0x0255
        case acIndentDecrease = 0x0256
        case acIndentIncrease = 0x0257
        case acNumberedList = 0x0258
        case acRestartNumbering = 0x0259
        case acBulletedList = 0x025A
        case acPromote = 0x025B
        case acDemote = 0x025C
        case acYes = 0x025D
        case acNo = 0x025E
        case acCancel = 0x025F
        case acCatalog = 0x0260
        case acBuyOrCheckout = 0x0261
        case acAddToCart = 0x0262
        case acExpand = 0x0263
        case acExpandAll = 0x0264
        case acCollapse = 0x0265
        case acCollapseAll = 0x0266
        case acPrintPreview = 0x0267
        case acPasteSpecial = 0x0268
        case acInsertMode = 0x0269
        case acDelete = 0x026A
        case acLock = 0x026B
        case acUnlock = 0x026C
        case acProtect = 0x026D
        case acUnprotect = 0x026E
        case acAttachComment = 0x026F
        case acDeleteComment = 0x0270
        case acViewComment = 0x0271
        case acSelectWord = 0x0272
        case acSelectSentence = 0x0273
        case acSelectParagraph = 0x0274
        case acSelectColumn = 0x0275
        case acSelectRow = 0x0276
        case acSelectTable = 0x0277
        case acSelectObject = 0x0278
        case acRedoOrRepeat = 0x0279
        case acSort = 0x027A
        case acSortAscending = 0x027B
        case acSortDescending = 0x027C
        case acFilter = 0x027D
        case acSetClock = 0x027E
        case acViewClock = 0x027F
        case acSelectTimeZone = 0x0280
        case acEditTimeZones = 0x0281
        case acSetAlarm = 0x0282
        case acClearAlarm = 0x0283
        case acSnoozeAlarm = 0x0284
        case acResetAlarm = 0x0285
        case acSynchronize = 0x0286
        case acSendOrReceive = 0x0287
        case acSendTo = 0x0288
        case acReply = 0x0289
        case acReplyAll = 0x028A
        case acForwardMsg = 0x028B
        case acSend = 0x028C
        case acAttachFile = 0x028D
        case acUpload = 0x028E
        case acDownloadSaveTargetAs = 0x028F
        case acSetBorders = 0x0290
        case acInsertRow = 0x0291
        case acInsertColumn = 0x0292
        case acInsertFile = 0x0293
        case acInsertPicture = 0x0294
        case acInsertObject = 0x0295
        case acInsertSymbol = 0x0296
        case acSaveAndClose = 0x0297
        case acRename = 0x0298
        case acMerge = 0x0299
        case acSplit = 0x029A
        case acDisributeHorizontally = 0x029B
        case acDistributeVertically = 0x029C
        case acNextKeyboardLayoutSelect = 0x029D
        case acNavigationGuidance = 0x029E
        case acDesktopShowAllWindows = 0x029F
        case acSoftKeyLeft = 0x02A0
        case acSoftKeyRight = 0x02A1
        case acDesktopShowAllApplications = 0x02A2
        case acIdleKeepAlive = 0x02B0
        case extendedKeyboardAttributesCollection = 0x02C0
        case keyboardFormFactor = 0x02C1
        case keyboardKeyType = 0x02C2
        case keyboardPhysicalLayout = 0x02C3
        case vendorSpecificKeyboardPhysicalLayout = 0x02C4
        case keyboardIETFLanguageTagIndex = 0x02C5
        case implementedKeyboardInputAssistControls = 0x02C6
        case keyboardInputAssistPrevious = 0x02C7
        case keyboardInputAssistNext = 0x02C8
        case keyboardInputAssistPreviousGroup = 0x02C9
        case keyboardInputAssistNextGroup = 0x02CA
        case keyboardInputAssistAccept = 0x02CB
        case keyboardInputAssistCancel = 0x02CC
        case privacyScreenToggle = 0x02D0
        case privacyScreenLevelDecrement = 0x02D1
        case privacyScreenLevelIncrement = 0x02D2
        case privacyScreenLevelMinimum = 0x02D3
        case privacyScreenLevelMaximum = 0x02D4
        case contactEdited = 0x0500
        case contactAdded = 0x0501
        case contactRecordActive = 0x0502
        case contactIndex = 0x0503
        case contactNickname = 0x0504
        case contactFirstName = 0x0505
        case contactLastName = 0x0506
        case contactFullName = 0x0507
        case contactPhoneNumberPersonal = 0x0508
        case contactPhoneNumberBusiness = 0x0509
        case contactPhoneNumberMobile = 0x050A
        case contactPhoneNumberPager = 0x050B
        case contactPhoneNumberFax = 0x050C
        case contactPhoneNumberOther = 0x050D
        case contactEmailPersonal = 0x050E
        case contactEmailBusiness = 0x050F
        case contactEmailOther = 0x0510
        case contactEmailMain = 0x0511
        case contactSpeedDialNumber = 0x0512
        case contactStatusFlag = 0x0513
        case contactMiscellaneous = 0x0514
        public static let page: UInt16 = 0x000C
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum DigitizersUsage: UInt16, Sendable {
        case digitizer = 0x0001
        case pen = 0x0002
        case lightPen = 0x0003
        case touchScreen = 0x0004
        case touchPad = 0x0005
        case whiteboard = 0x0006
        case coordinateMeasuringMachine = 0x0007
        case digitizer3D = 0x0008
        case stereoPlotter = 0x0009
        case articulatedArm = 0x000A
        case armature = 0x000B
        case multiplePointDigitizer = 0x000C
        case freeSpaceWand = 0x000D
        case deviceConfiguration = 0x000E
        case capacitiveHeatMapDigitizer = 0x000F
        case stylus = 0x0020
        case puck = 0x0021
        case finger = 0x0022
        case deviceSettings = 0x0023
        case characterGesture = 0x0024
        case tipPressure = 0x0030
        case barrelPressure = 0x0031
        case inRange = 0x0032
        case touch = 0x0033
        case untouch = 0x0034
        case tap = 0x0035
        case quality = 0x0036
        case dataValid = 0x0037
        case transducerIndex = 0x0038
        case tabletFunctionKeys = 0x0039
        case programChangeKeys = 0x003A
        case batteryStrength = 0x003B
        case invert = 0x003C
        case xTilt = 0x003D
        case yTilt = 0x003E
        case azimuth = 0x003F
        case altitude = 0x0040
        case twist = 0x0041
        case tipSwitch = 0x0042
        case secondaryTipSwitch = 0x0043
        case barrelSwitch = 0x0044
        case eraser = 0x0045
        case tabletPick = 0x0046
        case touchValid = 0x0047
        case width = 0x0048
        case height = 0x0049
        case contactIdentifier = 0x0051
        case deviceMode = 0x0052
        case deviceIdentifier = 0x0053
        case contactCount = 0x0054
        case contactCountMaximum = 0x0055
        case scanTime = 0x0056
        case surfaceSwitch = 0x0057
        case buttonSwitch = 0x0058
        case padType = 0x0059
        case secondaryBarrelSwitch = 0x005A
        case transducerSerialNumber = 0x005B
        case preferredColor = 0x005C
        case preferredColorIsLocked = 0x005D
        case preferredLineWidth = 0x005E
        case preferredLineWidthIsLocked = 0x005F
        case latencyMode = 0x0060
        case gestureCharacterQuality = 0x0061
        case characterGestureDataLength = 0x0062
        case characterGestureData = 0x0063
        case gestureCharacterEncoding = 0x0064
        case utf8CharacterGestureEncoding = 0x0065
        case utf16LittleEndianCharacterGestureEncoding = 0x0066
        case utf16BigEndianCharacterGestureEncoding = 0x0067
        case utf32LittleEndianCharacterGestureEncoding = 0x0068
        case utf32BigEndianCharacterGestureEncoding = 0x0069
        case capacitiveHeatMapProtocolVendorID = 0x006A
        case capacitiveHeatMapProtocolVersion = 0x006B
        case capacitiveHeatMapFrameData = 0x006C
        case gestureCharacterEnable = 0x006D
        case transducerSerialNumberPart2 = 0x006E
        case noPreferredColor = 0x006F
        case preferredLineStyle = 0x0070
        case preferredLineStyleIsLocked = 0x0071
        case ink = 0x0072
        case pencil = 0x0073
        case highlighter = 0x0074
        case chiselMarker = 0x0075
        case brush = 0x0076
        case noPreference = 0x0077
        case digitizerDiagnostic = 0x0080
        case digitizerError = 0x0081
        case errorNormalStatus = 0x0082
        case errorTransducersExceeded = 0x0083
        case errorFullTransFeaturesUnavailable = 0x0084
        case errorChargeLow = 0x0085
        case transducerSoftwareInfo = 0x0090
        case transducerVendorId = 0x0091
        case transducerProductId = 0x0092
        case deviceSupportedProtocols = 0x0093
        case transducerSupportedProtocols = 0x0094
        case noProtocol = 0x0095
        case wacomAESProtocol = 0x0096
        case usiProtocol = 0x0097
        case microsoftPenProtocol = 0x0098
        case supportedReportRates = 0x00A0
        case reportRate = 0x00A1
        case transducerConnected = 0x00A2
        case switchDisabled = 0x00A3
        case switchUnimplemented = 0x00A4
        case transducerSwitches = 0x00A5
        case transducerIndexSelector = 0x00A6
        case buttonPressThreshold = 0x00B0
        public static let page: UInt16 = 0x000D
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum HapticsUsage: UInt16, Sendable {
        case simpleHapticController = 0x0001
        case waveformList = 0x0010
        case durationList = 0x0011
        case autoTrigger = 0x0020
        case manualTrigger = 0x0021
        case autoTriggerAssociatedControl = 0x0022
        case intensity = 0x0023
        case repeatCount = 0x0024
        case retriggerPeriod = 0x0025
        case waveformVendorPage = 0x0026
        case waveformVendorID = 0x0027
        case waveformCutoffTime = 0x0028
        case waveformNone = 0x1001
        case waveformStop = 0x1002
        case waveformClick = 0x1003
        case waveformBuzzContinuous = 0x1004
        case waveformRumbleContinuous = 0x1005
        case waveformPress = 0x1006
        case waveformRelease = 0x1007
        case waveformHover = 0x1008
        case waveformSuccess = 0x1009
        case waveformError = 0x100A
        case waveformInkContinuous = 0x100B
        case waveformPencilContinuous = 0x100C
        case waveformMarkerContinuous = 0x100D
        case waveformChiselMarkerContinuous = 0x100E
        case waveformBrushContinuous = 0x100F
        case waveformEraserContinuous = 0x1010
        case waveformSparkleContinuous = 0x1011
        public static let page: UInt16 = 0x000E
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum PhysicalInputDeviceUsage: UInt16, Sendable {
        case physicalInputDevice = 0x0001
        case normal = 0x0020
        case setEffectReport = 0x0021
        case effectParameterBlockIndex = 0x0022
        case parameterBlockOffset = 0x0023
        case romFlag = 0x0024
        case effectType = 0x0025
        case etConstantForce = 0x0026
        case etRamp = 0x0027
        case etCustomForce = 0x0028
        case etSquare = 0x0030
        case etSine = 0x0031
        case etTriangle = 0x0032
        case etSawtoothUp = 0x0033
        case etSawtoothDown = 0x0034
        case etSpring = 0x0040
        case etDamper = 0x0041
        case etInertia = 0x0042
        case etFriction = 0x0043
        case duration = 0x0050
        case samplePeriod = 0x0051
        case gain = 0x0052
        case triggerButton = 0x0053
        case triggerRepeatInterval = 0x0054
        case axesEnable = 0x0055
        case directionEnable = 0x0056
        case direction = 0x0057
        case typeSpecificBlockOffset = 0x0058
        case blockType = 0x0059
        case setEnvelopeReport = 0x005A
        case attackLevel = 0x005B
        case attackTime = 0x005C
        case fadeLevel = 0x005D
        case fadeTime = 0x005E
        case setConditionReport = 0x005F
        case centerPointOffset = 0x0060
        case positiveCoefficient = 0x0061
        case negativeCoefficient = 0x0062
        case positiveSaturation = 0x0063
        case negativeSaturation = 0x0064
        case deadBand = 0x0065
        case downloadForceSample = 0x0066
        case isochCustomForceEnable = 0x0067
        case customForceDataReport = 0x0068
        case customForceData = 0x0069
        case customForceVendorDefinedData = 0x006A
        case setCustomForceReport = 0x006B
        case customForceDataOffset = 0x006C
        case sampleCount = 0x006D
        case setPeriodicReport = 0x006E
        case offset = 0x006F
        case magnitude = 0x0070
        case phase = 0x0071
        case period = 0x0072
        case setConstantForceReport = 0x0073
        case setRampForceReport = 0x0074
        case rampStart = 0x0075
        case rampEnd = 0x0076
        case effectOperationReport = 0x0077
        case effectOperation = 0x0078
        case opEffectStart = 0x0079
        case opEffectStartSolo = 0x007A
        case opEffectStop = 0x007B
        case loopCount = 0x007C
        case deviceGainReport = 0x007D
        case deviceGain = 0x007E
        case parameterBlockPoolsReport = 0x007F
        case ramPoolSize = 0x0080
        case romPoolSize = 0x0081
        case romEffectBlockCount = 0x0082
        case simultaneousEffectsMax = 0x0083
        case poolAlignment = 0x0084
        case parameterBlockMoveReport = 0x0085
        case moveSource = 0x0086
        case moveDestination = 0x0087
        case moveLength = 0x0088
        case effectParameterBlockLoadReport = 0x0089
        case effectParameterBlockLoadStatus = 0x008B
        case blockLoadSuccess = 0x008C
        case blockLoadFull = 0x008D
        case blockLoadError = 0x008E
        case blockHandle = 0x008F
        case effectParameterBlockFreeReport = 0x0090
        case typeSpecificBlockHandle = 0x0091
        case pidStateReport = 0x0092
        case effectPlaying = 0x0094
        case pidDeviceControlReport = 0x0095
        case pidDeviceControl = 0x0096
        case dcEnableActuators = 0x0097
        case dcDisableActuators = 0x0098
        case dcStopAllEffects = 0x0099
        case dcReset = 0x009A
        case dcPause = 0x009B
        case dcContinue = 0x009C
        case devicePaused = 0x009F
        case actuatorsEnabled = 0x00A0
        case safetySwitch = 0x00A4
        case actuatorOverrideSwitch = 0x00A5
        case actuatorPower = 0x00A6
        case startDelay = 0x00A7
        case parameterBlockSize = 0x00A8
        case deviceManagedPool = 0x00A9
        case sharedParameterBlocks = 0x00AA
        case createNewEffectParameterBlockReport = 0x00AB
        case ramPoolAvailable = 0x00AC
        public static let page: UInt16 = 0x000F
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum SOCUsage: UInt16, Sendable {
        case socControl = 0x0001
        case firmwareTransfer = 0x0002
        case firmwareFileId = 0x0003
        case fileOffsetInBytes = 0x0004
        case fileTransferSizeMaxInBytes = 0x0005
        case filePayload = 0x0006
        case filePayloadSizeInBytes = 0x0007
        case filePayloadContainsLastBytes = 0x0008
        case fileTransferStop = 0x0009
        case fileTransferTillEnd = 0x000A
        public static let page: UInt16 = 0x0011
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum EyeAndHeadTrackersUsage: UInt16, Sendable {
        case eyeTracker = 0x0001
        case headTracker = 0x0002
        case trackingData = 0x0010
        case capabilities = 0x0011
        case configuration = 0x0012
        case status = 0x0013
        case control = 0x0014
        case sensorTimestamp = 0x0020
        case positionX = 0x0021
        case positionY = 0x0022
        case positionZ = 0x0023
        case gazePoint = 0x0024
        case leftEyePosition = 0x0025
        case rightEyePosition = 0x0026
        case headPosition = 0x0027
        case headDirectionPoint = 0x0028
        case rotationAboutXAxis = 0x0029
        case rotationAboutYAxis = 0x002A
        case rotationAboutZAxis = 0x002B
        case trackerQuality = 0x0100
        case minimumTrackingDistance = 0x0101
        case optimumTrackingDistance = 0x0102
        case maximumTrackingDistance = 0x0103
        case maximumScreenPlaneWidth = 0x0104
        case maximumScreenPlaneHeight = 0x0105
        case displayManufacturerID = 0x0200
        case displayProductID = 0x0201
        case displaySerialNumber = 0x0202
        case displayManufacturerDate = 0x0203
        case calibratedScreenWidth = 0x0204
        case calibratedScreenHeight = 0x0205
        case samplingFrequency = 0x0300
        case configurationStatus = 0x0301
        case deviceModeRequest = 0x0400
        public static let page: UInt16 = 0x0012
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum AuxiliaryDisplayUsage: UInt16, Sendable {
        case alphanumericDisplay = 0x0001
        case auxiliaryDisplay = 0x0002
        case displayAttributesReport = 0x0020
        case asciiCharacterSet = 0x0021
        case dataReadBack = 0x0022
        case fontReadBack = 0x0023
        case displayControlReport = 0x0024
        case clearDisplay = 0x0025
        case displayEnable = 0x0026
        case screenSaverDelay = 0x0027
        case screenSaverEnable = 0x0028
        case verticalScroll = 0x0029
        case horizontalScroll = 0x002A
        case characterReport = 0x002B
        case displayData = 0x002C
        case displayStatus = 0x002D
        case statNotReady = 0x002E
        case statReady = 0x002F
        case errorNotALoadableCharacter = 0x0030
        case errorFontDataCannotBeRead = 0x0031
        case cursorPositionReport = 0x0032
        case row = 0x0033
        case column = 0x0034
        case rows = 0x0035
        case columns = 0x0036
        case cursorPixelPositioning = 0x0037
        case cursorMode = 0x0038
        case cursorEnable = 0x0039
        case cursorBlink = 0x003A
        case fontReport = 0x003B
        case fontData = 0x003C
        case characterWidth = 0x003D
        case characterHeight = 0x003E
        case characterSpacingHorizontal = 0x003F
        case characterSpacingVertical = 0x0040
        case unicodeCharacterSet = 0x0041
        case font7Segment = 0x0042
        case sevenSegmentDirectMap = 0x0043
        case font14Segment = 0x0044
        case fourteenSegmentDirectMap = 0x0045
        case displayBrightness = 0x0046
        case displayContrast = 0x0047
        case characterAttribute = 0x0048
        case attributeReadback = 0x0049
        case attributeData = 0x004A
        case charAttrEnhance = 0x004B
        case charAttrUnderline = 0x004C
        case charAttrBlink = 0x004D
        case bitmapSizeX = 0x0080
        case bitmapSizeY = 0x0081
        case maxBlitSize = 0x0082
        case bitDepthFormat = 0x0083
        case displayOrientation = 0x0084
        case paletteReport = 0x0085
        case paletteDataSize = 0x0086
        case paletteDataOffset = 0x0087
        case paletteData = 0x0088
        case blitReport = 0x008A
        case blitRectangleX1 = 0x008B
        case blitRectangleY1 = 0x008C
        case blitRectangleX2 = 0x008D
        case blitRectangleY2 = 0x008E
        case blitData = 0x008F
        case softButton = 0x0090
        case softButtonID = 0x0091
        case softButtonSide = 0x0092
        case softButtonOffset1 = 0x0093
        case softButtonOffset2 = 0x0094
        case softButtonReport = 0x0095
        case softKeys = 0x00C2
        case displayDataExtensions = 0x00CC
        case characterMapping = 0x00CF
        case unicodeEquivalent = 0x00DD
        case characterPageMapping = 0x00DF
        case requestReport = 0x00FF
        public static let page: UInt16 = 0x0014
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum SensorsUsage: UInt16, Sendable {
        case sensor = 0x0001
        case biometric = 0x0010
        case biometricHumanPresence = 0x0011
        case biometricHumanProximity = 0x0012
        case biometricHumanTouch = 0x0013
        case biometricBloodPressure = 0x0014
        case biometricBodyTemperature = 0x0015
        case biometricHeartRate = 0x0016
        case biometricHeartRateVariability = 0x0017
        case biometricPeripheralOxygenSaturation = 0x0018
        case biometricRespiratoryRate = 0x0019
        case electrical = 0x0020
        case electricalCapacitance = 0x0021
        case electricalCurrent = 0x0022
        case electricalPower = 0x0023
        case electricalInductance = 0x0024
        case electricalResistance = 0x0025
        case electricalVoltage = 0x0026
        case electricalPotentiometer = 0x0027
        case electricalFrequency = 0x0028
        case electricalPeriod = 0x0029
        case environmental = 0x0030
        case environmentalAtmosphericPressure = 0x0031
        case environmentalHumidity = 0x0032
        case environmentalTemperature = 0x0033
        case environmentalWindDirection = 0x0034
        case environmentalWindSpeed = 0x0035
        case environmentalAirQuality = 0x0036
        case environmentalHeatIndex = 0x0037
        case environmentalSurfaceTemperature = 0x0038
        case environmentalVolatileOrganicCompounds = 0x0039
        case environmentalObjectPresence = 0x003A
        case environmentalObjectProximity = 0x003B
        case light = 0x0040
        case lightAmbientLight = 0x0041
        case lightConsumerInfrared = 0x0042
        case lightInfraredLight = 0x0043
        case lightVisibleLight = 0x0044
        case lightUltravioletLight = 0x0045
        case location = 0x0050
        case locationBroadcast = 0x0051
        case locationDeadReckoning = 0x0052
        case locationGPSGlobalPositioningSystem = 0x0053
        case locationLookup = 0x0054
        case locationOther = 0x0055
        case locationStatic = 0x0056
        case locationTriangulation = 0x0057
        case mechanical = 0x0060
        case mechanicalBooleanSwitch = 0x0061
        case mechanicalBooleanSwitchArray = 0x0062
        case mechanicalMultivalueSwitch = 0x0063
        case mechanicalForce = 0x0064
        case mechanicalPressure = 0x0065
        case mechanicalStrain = 0x0066
        case mechanicalWeight = 0x0067
        case mechanicalHapticVibrator = 0x0068
        case mechanicalHallEffectSwitch = 0x0069
        case motion = 0x0070
        case motionAccelerometer1D = 0x0071
        case motionAccelerometer2D = 0x0072
        case motionAccelerometer3D = 0x0073
        case motionGyrometer1D = 0x0074
        case motionGyrometer2D = 0x0075
        case motionGyrometer3D = 0x0076
        case motionMotionDetector = 0x0077
        case motionSpeedometer = 0x0078
        case motionAccelerometer = 0x0079
        case motionGyrometer = 0x007A
        case motionGravityVector = 0x007B
        case motionLinearAccelerometer = 0x007C
        case orientation = 0x0080
        case orientationCompass1D = 0x0081
        case orientationCompass2D = 0x0082
        case orientationCompass3D = 0x0083
        case orientationInclinometer1D = 0x0084
        case orientationInclinometer2D = 0x0085
        case orientationInclinometer3D = 0x0086
        case orientationDistance1D = 0x0087
        case orientationDistance2D = 0x0088
        case orientationDistance3D = 0x0089
        case orientationDeviceOrientation = 0x008A
        case orientationCompass = 0x008B
        case orientationInclinometer = 0x008C
        case orientationDistance = 0x008D
        case orientationRelativeOrientation = 0x008E
        case orientationSimpleOrientation = 0x008F
        case scanner = 0x0090
        case scannerBarcode = 0x0091
        case scannerRFID = 0x0092
        case scannerNFC = 0x0093
        case time = 0x00A0
        case timeAlarmTimer = 0x00A1
        case timeRealTimeClock = 0x00A2
        case personalActivity = 0x00B0
        case personalActivityActivityDetection = 0x00B1
        case personalActivityDevicePosition = 0x00B2
        case personalActivityPedometer = 0x00B3
        case personalActivityStepDetection = 0x00B4
        case orientationExtended = 0x00C0
        case orientationExtendedGeomagneticOrientation = 0x00C1
        case orientationExtendedMagnetometer = 0x00C2
        case gesture = 0x00D0
        case gestureChassisFlipGesture = 0x00D1
        case gestureHingeFoldGesture = 0x00D2
        case other = 0x00E0
        case otherCustom = 0x00E1
        case otherGeneric = 0x00E2
        case otherGenericEnumerator = 0x00E3
        case otherHingeAngle = 0x00E4
        case vendorReserved1 = 0x00F0
        case vendorReserved2 = 0x00F1
        case vendorReserved3 = 0x00F2
        case vendorReserved4 = 0x00F3
        case vendorReserved5 = 0x00F4
        case vendorReserved6 = 0x00F5
        case vendorReserved7 = 0x00F6
        case vendorReserved8 = 0x00F7
        case vendorReserved9 = 0x00F8
        case vendorReserved10 = 0x00F9
        case vendorReserved11 = 0x00FA
        case vendorReserved12 = 0x00FB
        case vendorReserved13 = 0x00FC
        case vendorReserved14 = 0x00FD
        case vendorReserved15 = 0x00FE
        case vendorReserved16 = 0x00FF
        case event = 0x0200
        case eventSensorState = 0x0201
        case eventSensorEvent = 0x0202
        case property = 0x0300
        case propertyFriendlyName = 0x0301
        case propertyPersistentUniqueID = 0x0302
        case propertySensorStatus = 0x0303
        case propertyMinimumReportInterval = 0x0304
        case propertySensorManufacturer = 0x0305
        case propertySensorModel = 0x0306
        case propertySensorSerialNumber = 0x0307
        case propertySensorDescription = 0x0308
        case propertySensorConnectionType = 0x0309
        case propertySensorDevicePath = 0x030A
        case propertyHardwareRevision = 0x030B
        case propertyFirmwareVersion = 0x030C
        case propertyReleaseDate = 0x030D
        case propertyReportInterval = 0x030E
        case propertyChangeSensitivityAbsolute = 0x030F
        case propertyChangeSensitivityPercentOfRange = 0x0310
        case propertyChangeSensitivityPercentRelative = 0x0311
        case propertyAccuracy = 0x0312
        case propertyResolution = 0x0313
        case propertyMaximum = 0x0314
        case propertyMinimum = 0x0315
        case propertyReportingState = 0x0316
        case propertySamplingRate = 0x0317
        case propertyResponseCurve = 0x0318
        case propertyPowerState = 0x0319
        case propertyMaximumFIFOEvents = 0x031A
        case propertyReportLatency = 0x031B
        case propertyFlushFIFOEvents = 0x031C
        case propertyMaximumPowerConsumption = 0x031D
        case propertyIsPrimary = 0x031E
        case propertyHumanPresenceDetectionType = 0x031F
        case dataFieldLocation = 0x0400
        case dataFieldAltitudeAntennaSeaLevel = 0x0402
        case dataFieldDifferentialReferenceStationID = 0x0403
        case dataFieldAltitudeEllipsoidError = 0x0404
        case dataFieldAltitudeEllipsoid = 0x0405
        case dataFieldAltitudeSeaLevelError = 0x0406
        case dataFieldAltitudeSeaLevel = 0x0407
        case dataFieldDifferentialGPSDataAge = 0x0408
        case dataFieldErrorRadius = 0x0409
        case dataFieldFixQuality = 0x040A
        case dataFieldFixType = 0x040B
        case dataFieldGeoidalSeparation = 0x040C
        case dataFieldGPSOperationMode = 0x040D
        case dataFieldGPSSelectionMode = 0x040E
        case dataFieldGPSStatus = 0x040F
        case dataFieldPositionDilutionOfPrecision = 0x0410
        case dataFieldHorizontalDilutionOfPrecision = 0x0411
        case dataFieldVerticalDilutionOfPrecision = 0x0412
        case dataFieldLatitude = 0x0413
        case dataFieldLongitude = 0x0414
        case dataFieldTrueHeading = 0x0415
        case dataFieldMagneticHeading = 0x0416
        case dataFieldMagneticVariation = 0x0417
        case dataFieldSpeed = 0x0418
        case dataFieldSatellitesInView = 0x0419
        case dataFieldSatellitesInViewAzimuth = 0x041A
        case dataFieldSatellitesInViewElevation = 0x041B
        case dataFieldSatellitesInViewIDs = 0x041C
        case dataFieldSatellitesInViewPRNs = 0x041D
        case dataFieldSatellitesInViewSOrNRatios = 0x041E
        case dataFieldSatellitesUsedCount = 0x041F
        case dataFieldSatellitesUsedPRNs = 0x0420
        case dataFieldNMEASentence = 0x0421
        case dataFieldAddressLine1 = 0x0422
        case dataFieldAddressLine2 = 0x0423
        case dataFieldCity = 0x0424
        case dataFieldStateOrProvince = 0x0425
        case dataFieldCountryOrRegion = 0x0426
        case dataFieldPostalCode = 0x0427
        case propertyLocation = 0x042A
        case propertyLocationDesiredAccuracy = 0x042B
        case dataFieldEnvironmental = 0x0430
        case dataFieldAtmosphericPressure = 0x0431
        case dataFieldRelativeHumidity = 0x0433
        case dataFieldTemperature = 0x0434
        case dataFieldWindDirection = 0x0435
        case dataFieldWindSpeed = 0x0436
        case dataFieldAirQualityIndex = 0x0437
        case dataFieldEquivalentCO2 = 0x0438
        case dataFieldVolatileOrganicCompoundConcentration = 0x0439
        case dataFieldObjectPresence = 0x043A
        case dataFieldObjectProximityRange = 0x043B
        case dataFieldObjectProximityOutOfRange = 0x043C
        case propertyEnvironmental = 0x0440
        case propertyReferencePressure = 0x0441
        case dataFieldMotion = 0x0450
        case dataFieldMotionState = 0x0451
        case dataFieldAcceleration = 0x0452
        case dataFieldAccelerationAxisX = 0x0453
        case dataFieldAccelerationAxisY = 0x0454
        case dataFieldAccelerationAxisZ = 0x0455
        case dataFieldAngularVelocity = 0x0456
        case dataFieldAngularVelocityAboutXAxis = 0x0457
        case dataFieldAngularVelocityAboutYAxis = 0x0458
        case dataFieldAngularVelocityAboutZAxis = 0x0459
        case dataFieldAngularPosition = 0x045A
        case dataFieldAngularPositionAboutXAxis = 0x045B
        case dataFieldAngularPositionAboutYAxis = 0x045C
        case dataFieldAngularPositionAboutZAxis = 0x045D
        case dataFieldMotionSpeed = 0x045E
        case dataFieldMotionIntensity = 0x045F
        case dataFieldOrientation = 0x0470
        case dataFieldHeading = 0x0471
        case dataFieldHeadingXAxis = 0x0472
        case dataFieldHeadingYAxis = 0x0473
        case dataFieldHeadingZAxis = 0x0474
        case dataFieldHeadingCompensatedMagneticNorth = 0x0475
        case dataFieldHeadingCompensatedTrueNorth = 0x0476
        case dataFieldHeadingMagneticNorth = 0x0477
        case dataFieldHeadingTrueNorth = 0x0478
        case dataFieldDistance = 0x0479
        case dataFieldDistanceXAxis = 0x047A
        case dataFieldDistanceYAxis = 0x047B
        case dataFieldDistanceZAxis = 0x047C
        case dataFieldDistanceOutOfRange = 0x047D
        case dataFieldTilt = 0x047E
        case dataFieldTiltXAxis = 0x047F
        case dataFieldTiltYAxis = 0x0480
        case dataFieldTiltZAxis = 0x0481
        case dataFieldRotationMatrix = 0x0482
        case dataFieldQuaternion = 0x0483
        case dataFieldMagneticFlux = 0x0484
        case dataFieldMagneticFluxXAxis = 0x0485
        case dataFieldMagneticFluxYAxis = 0x0486
        case dataFieldMagneticFluxZAxis = 0x0487
        case dataFieldMagnetometerAccuracy = 0x0488
        case dataFieldSimpleOrientationDirection = 0x0489
        case dataFieldMechanical = 0x0490
        case dataFieldBooleanSwitchState = 0x0491
        case dataFieldBooleanSwitchArrayStates = 0x0492
        case dataFieldMultivalueSwitchValue = 0x0493
        case dataFieldForce = 0x0494
        case dataFieldAbsolutePressure = 0x0495
        case dataFieldGaugePressure = 0x0496
        case dataFieldStrain = 0x0497
        case dataFieldWeight = 0x0498
        case propertyMechanical = 0x04A0
        case propertyVibrationState = 0x04A1
        case propertyForwardVibrationSpeed = 0x04A2
        case propertyBackwardVibrationSpeed = 0x04A3
        case dataFieldBiometric = 0x04B0
        case dataFieldHumanPresence = 0x04B1
        case dataFieldHumanProximityRange = 0x04B2
        case dataFieldHumanProximityOutOfRange = 0x04B3
        case dataFieldHumanTouchState = 0x04B4
        case dataFieldBloodPressure = 0x04B5
        case dataFieldBloodPressureDiastolic = 0x04B6
        case dataFieldBloodPressureSystolic = 0x04B7
        case dataFieldHeartRate = 0x04B8
        case dataFieldRestingHeartRate = 0x04B9
        case dataFieldHeartbeatInterval = 0x04BA
        case dataFieldRespiratoryRate = 0x04BB
        case dataFieldSpO2 = 0x04BC
        case dataFieldHumanAttentionDetected = 0x04BD
        case dataFieldLight = 0x04D0
        case dataFieldIlluminance = 0x04D1
        case dataFieldColorTemperature = 0x04D2
        case dataFieldChromaticity = 0x04D3
        case dataFieldChromaticityX = 0x04D4
        case dataFieldChromaticityY = 0x04D5
        case dataFieldConsumerIRSentenceReceive = 0x04D6
        case dataFieldInfraredLight = 0x04D7
        case dataFieldRedLight = 0x04D8
        case dataFieldGreenLight = 0x04D9
        case dataFieldBlueLight = 0x04DA
        case dataFieldUltravioletALight = 0x04DB
        case dataFieldUltravioletBLight = 0x04DC
        case dataFieldUltravioletIndex = 0x04DD
        case dataFieldNearInfraredLight = 0x04DE
        case propertyLight = 0x04DF
        case propertyConsumerIRSentenceSend = 0x04E0
        case propertyAutoBrightnessPreferred = 0x04E2
        case propertyAutoColorPreferred = 0x04E3
        case dataFieldScanner = 0x04F0
        case dataFieldRFIDTag40Bit = 0x04F1
        case dataFieldNFCSentenceReceive = 0x04F2
        case propertyScanner = 0x04F8
        case propertyNFCSentenceSend = 0x04F9
        case dataFieldElectrical = 0x0500
        case dataFieldCapacitance = 0x0501
        case dataFieldCurrent = 0x0502
        case dataFieldElectricalPower = 0x0503
        case dataFieldInductance = 0x0504
        case dataFieldResistance = 0x0505
        case dataFieldVoltage = 0x0506
        case dataFieldFrequency = 0x0507
        case dataFieldPeriod = 0x0508
        case dataFieldPercentOfRange = 0x0509
        case dataFieldTime = 0x0520
        case dataFieldYear = 0x0521
        case dataFieldMonth = 0x0522
        case dataFieldDay = 0x0523
        case dataFieldDayOfWeek = 0x0524
        case dataFieldHour = 0x0525
        case dataFieldMinute = 0x0526
        case dataFieldSecond = 0x0527
        case dataFieldMillisecond = 0x0528
        case dataFieldTimestamp = 0x0529
        case dataFieldJulianDayOfYear = 0x052A
        case dataFieldTimeSinceSystemBoot = 0x052B
        case propertyTime = 0x0530
        case propertyTimeZoneOffsetFromUTC = 0x0531
        case propertyTimeZoneName = 0x0532
        case propertyDaylightSavingsTimeObserved = 0x0533
        case propertyTimeTrimAdjustment = 0x0534
        case propertyArmAlarm = 0x0535
        case dataFieldCustom = 0x0540
        case dataFieldCustomUsage = 0x0541
        case dataFieldCustomBooleanArray = 0x0542
        case dataFieldCustomValue = 0x0543
        case dataFieldCustomValue1 = 0x0544
        case dataFieldCustomValue2 = 0x0545
        case dataFieldCustomValue3 = 0x0546
        case dataFieldCustomValue4 = 0x0547
        case dataFieldCustomValue5 = 0x0548
        case dataFieldCustomValue6 = 0x0549
        case dataFieldCustomValue7 = 0x054A
        case dataFieldCustomValue8 = 0x054B
        case dataFieldCustomValue9 = 0x054C
        case dataFieldCustomValue10 = 0x054D
        case dataFieldCustomValue11 = 0x054E
        case dataFieldCustomValue12 = 0x054F
        case dataFieldCustomValue13 = 0x0550
        case dataFieldCustomValue14 = 0x0551
        case dataFieldCustomValue15 = 0x0552
        case dataFieldCustomValue16 = 0x0553
        case dataFieldCustomValue17 = 0x0554
        case dataFieldCustomValue18 = 0x0555
        case dataFieldCustomValue19 = 0x0556
        case dataFieldCustomValue20 = 0x0557
        case dataFieldCustomValue21 = 0x0558
        case dataFieldCustomValue22 = 0x0559
        case dataFieldCustomValue23 = 0x055A
        case dataFieldCustomValue24 = 0x055B
        case dataFieldCustomValue25 = 0x055C
        case dataFieldCustomValue26 = 0x055D
        case dataFieldCustomValue27 = 0x055E
        case dataFieldCustomValue28 = 0x055F
        case dataFieldGeneric = 0x0560
        case dataFieldGenericGUIDOrPropertyKey = 0x0561
        case dataFieldGenericCategoryGUID = 0x0562
        case dataFieldGenericTypeGUID = 0x0563
        case dataFieldGenericEventPropertyKey = 0x0564
        case dataFieldGenericPropertyPropertyKey = 0x0565
        case dataFieldGenericDataFieldPropertyKey = 0x0566
        case dataFieldGenericEvent = 0x0567
        case dataFieldGenericProperty = 0x0568
        case dataFieldGenericDataField = 0x0569
        case dataFieldEnumeratorTableRowIndex = 0x056A
        case dataFieldEnumeratorTableRowCount = 0x056B
        case dataFieldGenericGUIDOrPropertyKeyKind = 0x056C
        case dataFieldGenericGUID = 0x056D
        case dataFieldGenericPropertyKey = 0x056E
        case dataFieldGenericTopLevelCollectionID = 0x056F
        case dataFieldGenericReportID = 0x0570
        case dataFieldGenericReportItemPositionIndex = 0x0571
        case dataFieldGenericFirmwareVARTYPE = 0x0572
        case dataFieldGenericUnitOfMeasure = 0x0573
        case dataFieldGenericUnitExponent = 0x0574
        case dataFieldGenericReportSize = 0x0575
        case dataFieldGenericReportCount = 0x0576
        case propertyGeneric = 0x0580
        case propertyEnumeratorTableRowIndex = 0x0581
        case propertyEnumeratorTableRowCount = 0x0582
        case dataFieldPersonalActivity = 0x0590
        case dataFieldActivityType = 0x0591
        case dataFieldActivityState = 0x0592
        case dataFieldDevicePosition = 0x0593
        case dataFieldStepCount = 0x0594
        case dataFieldStepCountReset = 0x0595
        case dataFieldStepDuration = 0x0596
        case dataFieldStepType = 0x0597
        case propertyMinimumActivityDetectionInterval = 0x05A0
        case propertySupportedActivityTypes = 0x05A1
        case propertySubscribedActivityTypes = 0x05A2
        case propertySupportedStepTypes = 0x05A3
        case propertySubscribedStepTypes = 0x05A4
        case propertyFloorHeight = 0x05A5
        case dataFieldCustomTypeID = 0x05B0
        case propertyCustom = 0x05C0
        case propertyCustomValue1 = 0x05C1
        case propertyCustomValue2 = 0x05C2
        case propertyCustomValue3 = 0x05C3
        case propertyCustomValue4 = 0x05C4
        case propertyCustomValue5 = 0x05C5
        case propertyCustomValue6 = 0x05C6
        case propertyCustomValue7 = 0x05C7
        case propertyCustomValue8 = 0x05C8
        case propertyCustomValue9 = 0x05C9
        case propertyCustomValue10 = 0x05CA
        case propertyCustomValue11 = 0x05CB
        case propertyCustomValue12 = 0x05CC
        case propertyCustomValue13 = 0x05CD
        case propertyCustomValue14 = 0x05CE
        case propertyCustomValue15 = 0x05CF
        case propertyCustomValue16 = 0x05D0
        case dataFieldHinge = 0x05E0
        case dataFieldHingeAngle = 0x05E1
        case dataFieldGestureSensor = 0x05F0
        case dataFieldGestureState = 0x05F1
        case dataFieldHingeFoldInitialAngle = 0x05F2
        case dataFieldHingeFoldFinalAngle = 0x05F3
        case dataFieldHingeFoldContributingPanel = 0x05F4
        case dataFieldHingeFoldType = 0x05F5
        case sensorStateUndefined = 0x0800
        case sensorStateReady = 0x0801
        case sensorStateNotAvailable = 0x0802
        case sensorStateNoData = 0x0803
        case sensorStateInitializing = 0x0804
        case sensorStateAccessDenied = 0x0805
        case sensorStateError = 0x0806
        case sensorEventUnknown = 0x0810
        case sensorEventStateChanged = 0x0811
        case sensorEventPropertyChanged = 0x0812
        case sensorEventDataUpdated = 0x0813
        case sensorEventPollResponse = 0x0814
        case sensorEventChangeSensitivity = 0x0815
        case sensorEventRangeMaximumReached = 0x0816
        case sensorEventRangeMinimumReached = 0x0817
        case sensorEventHighThresholdCrossUpward = 0x0818
        case sensorEventHighThresholdCrossDownward = 0x0819
        case sensorEventLowThresholdCrossUpward = 0x081A
        case sensorEventLowThresholdCrossDownward = 0x081B
        case sensorEventZeroThresholdCrossUpward = 0x081C
        case sensorEventZeroThresholdCrossDownward = 0x081D
        case sensorEventPeriodExceeded = 0x081E
        case sensorEventFrequencyExceeded = 0x081F
        case sensorEventComplexTrigger = 0x0820
        case connectionTypePCIntegrated = 0x0830
        case connectionTypePCAttached = 0x0831
        case connectionTypePCExternal = 0x0832
        case reportingStateReportNoEvents = 0x0840
        case reportingStateReportAllEvents = 0x0841
        case reportingStateReportThresholdEvents = 0x0842
        case reportingStateWakeOnNoEvents = 0x0843
        case reportingStateWakeOnAllEvents = 0x0844
        case reportingStateWakeOnThresholdEvents = 0x0845
        case powerStateUndefined = 0x0850
        case powerStateD0FullPower = 0x0851
        case powerStateD1LowPower = 0x0852
        case powerStateD2StandbyPowerWithWakeup = 0x0853
        case powerStateD3SleepWithWakeup = 0x0854
        case powerStateD4PowerOff = 0x0855
        case accuracyDefault = 0x0860
        case accuracyHigh = 0x0861
        case accuracyMedium = 0x0862
        case accuracyLow = 0x0863
        case fixQualityNoFix = 0x0870
        case fixQualityGPS = 0x0871
        case fixQualityDGPS = 0x0872
        case fixTypeNoFix = 0x0880
        case fixTypeGPSSPSModeFixValid = 0x0881
        case fixTypeDGPSSPSModeFixValid = 0x0882
        case fixTypeGPSPPSModeFixValid = 0x0883
        case fixTypeRealTimeKinematic = 0x0884
        case fixTypeFloatRTK = 0x0885
        case fixTypeEstimatedDeadReckoned = 0x0886
        case fixTypeManualInputMode = 0x0887
        case fixTypeSimulatorMode = 0x0888
        case gpsOperationModeManual = 0x0890
        case gpsOperationModeAutomatic = 0x0891
        case gpsSelectionModeAutonomous = 0x08A0
        case gpsSelectionModeDGPS = 0x08A1
        case gpsSelectionModeEstimatedDeadReckoned = 0x08A2
        case gpsSelectionModeManualInput = 0x08A3
        case gpsSelectionModeSimulator = 0x08A4
        case gpsSelectionModeDataNotValid = 0x08A5
        case gpsStatusDataValid = 0x08B0
        case gpsStatusDataNotValid = 0x08B1
        case dayOfWeekSunday = 0x08C0
        case dayOfWeekMonday = 0x08C1
        case dayOfWeekTuesday = 0x08C2
        case dayOfWeekWednesday = 0x08C3
        case dayOfWeekThursday = 0x08C4
        case dayOfWeekFriday = 0x08C5
        case dayOfWeekSaturday = 0x08C6
        case kindCategory = 0x08D0
        case kindType = 0x08D1
        case kindEvent = 0x08D2
        case kindProperty = 0x08D3
        case kindDataField = 0x08D4
        case magnetometerAccuracyLow = 0x08E0
        case magnetometerAccuracyMedium = 0x08E1
        case magnetometerAccuracyHigh = 0x08E2
        case simpleOrientationDirectionNotRotated = 0x08F0
        case simpleOrientationDirectionRotated90DegreesCCW = 0x08F1
        case simpleOrientationDirectionRotated180DegreesCCW = 0x08F2
        case simpleOrientationDirectionRotated270DegreesCCW = 0x08F3
        case simpleOrientationDirectionFaceUp = 0x08F4
        case simpleOrientationDirectionFaceDown = 0x08F5
        case variableTypeNULL = 0x0900
        case variableTypeBool = 0x0901
        case variableTypeUI1 = 0x0902
        case variableTypeI1 = 0x0903
        case variableTypeUI2 = 0x0904
        case variableTypeI2 = 0x0905
        case variableTypeUI4 = 0x0906
        case variableTypeI4 = 0x0907
        case variableTypeUI8 = 0x0908
        case variableTypeI8 = 0x0909
        case variableTypeR4 = 0x090A
        case variableTypeR8 = 0x090B
        case variableTypeWSTR = 0x090C
        case variableTypeSTR = 0x090D
        case variableTypeCLSID = 0x090E
        case variableTypeVectorVariableTypeUI1 = 0x090F
        case variableTypeF16E0 = 0x0910
        case variableTypeF16E1 = 0x0911
        case variableTypeF16E2 = 0x0912
        case variableTypeF16E3 = 0x0913
        case variableTypeF16E4 = 0x0914
        case variableTypeF16E5 = 0x0915
        case variableTypeF16E6 = 0x0916
        case variableTypeF16E7 = 0x0917
        case variableTypeF16E8 = 0x0918
        case variableTypeF16E9 = 0x0919
        case variableTypeF16EA = 0x091A
        case variableTypeF16EB = 0x091B
        case variableTypeF16EC = 0x091C
        case variableTypeF16ED = 0x091D
        case variableTypeF16EE = 0x091E
        case variableTypeF16EF = 0x091F
        case variableTypeF32E0 = 0x0920
        case variableTypeF32E1 = 0x0921
        case variableTypeF32E2 = 0x0922
        case variableTypeF32E3 = 0x0923
        case variableTypeF32E4 = 0x0924
        case variableTypeF32E5 = 0x0925
        case variableTypeF32E6 = 0x0926
        case variableTypeF32E7 = 0x0927
        case variableTypeF32E8 = 0x0928
        case variableTypeF32E9 = 0x0929
        case variableTypeF32EA = 0x092A
        case variableTypeF32EB = 0x092B
        case variableTypeF32EC = 0x092C
        case variableTypeF32ED = 0x092D
        case variableTypeF32EE = 0x092E
        case variableTypeF32EF = 0x092F
        case activityTypeUnknown = 0x0930
        case activityTypeStationary = 0x0931
        case activityTypeFidgeting = 0x0932
        case activityTypeWalking = 0x0933
        case activityTypeRunning = 0x0934
        case activityTypeInVehicle = 0x0935
        case activityTypeBiking = 0x0936
        case activityTypeIdle = 0x0937
        case unitNotSpecified = 0x0940
        case unitLux = 0x0941
        case unitDegreesKelvin = 0x0942
        case unitDegreesCelsius = 0x0943
        case unitPascal = 0x0944
        case unitNewton = 0x0945
        case unitMetersOrSecond = 0x0946
        case unitKilogram = 0x0947
        case unitMeter = 0x0948
        case unitMetersOrSecondOrSecond = 0x0949
        case unitFarad = 0x094A
        case unitAmpere = 0x094B
        case unitWatt = 0x094C
        case unitHenry = 0x094D
        case unitOhm = 0x094E
        case unitVolt = 0x094F
        case unitHertz = 0x0950
        case unitBar = 0x0951
        case unitDegreesAntiClockwise = 0x0952
        case unitDegreesClockwise = 0x0953
        case unitDegrees = 0x0954
        case unitDegreesOrSecond = 0x0955
        case unitDegreesOrSecondOrSecond = 0x0956
        case unitKnot = 0x0957
        case unitPercent = 0x0958
        case unitSecond = 0x0959
        case unitMillisecond = 0x095A
        case unitG = 0x095B
        case unitBytes = 0x095C
        case unitMilligauss = 0x095D
        case unitBits = 0x095E
        case activityStateNoStateChange = 0x0960
        case activityStateStartActivity = 0x0961
        case activityStateEndActivity = 0x0962
        case exponent0 = 0x0970
        case exponent1 = 0x0971
        case exponent2 = 0x0972
        case exponent3 = 0x0973
        case exponent4 = 0x0974
        case exponent5 = 0x0975
        case exponent6 = 0x0976
        case exponent7 = 0x0977
        case exponent8 = 0x0978
        case exponent9 = 0x0979
        case exponentA = 0x097A
        case exponentB = 0x097B
        case exponentC = 0x097C
        case exponentD = 0x097D
        case exponentE = 0x097E
        case exponentF = 0x097F
        case devicePositionUnknown = 0x0980
        case devicePositionUnchanged = 0x0981
        case devicePositionOnDesk = 0x0982
        case devicePositionInHand = 0x0983
        case devicePositionMovingInBag = 0x0984
        case devicePositionStationaryInBag = 0x0985
        case stepTypeUnknown = 0x0990
        case stepTypeRunning = 0x0991
        case stepTypeWalking = 0x0992
        case gestureStateUnknown = 0x09A0
        case gestureStateStarted = 0x09A1
        case gestureStateCompleted = 0x09A2
        case gestureStateCancelled = 0x09A3
        case hingeFoldContributingPanelUnknown = 0x09B0
        case hingeFoldContributingPanelPanel1 = 0x09B1
        case hingeFoldContributingPanelPanel2 = 0x09B2
        case hingeFoldContributingPanelBoth = 0x09B3
        case hingeFoldTypeUnknown = 0x09B4
        case hingeFoldTypeIncreasing = 0x09B5
        case hingeFoldTypeDecreasing = 0x09B6
        case humanPresenceDetectionTypeVendorDefinedNonBiometric = 0x09C0
        case humanPresenceDetectionTypeVendorDefinedBiometric = 0x09C1
        case humanPresenceDetectionTypeFacialBiometric = 0x09C2
        case humanPresenceDetectionTypeAudioBiometric = 0x09C3
        case modifierChangeSensitivityAbsolute = 0x1000
        case modifierMaximum = 0x2000
        case modifierMinimum = 0x3000
        case modifierAccuracy = 0x4000
        case modifierResolution = 0x5000
        case modifierThresholdHigh = 0x6000
        case modifierThresholdLow = 0x7000
        case modifierCalibrationOffset = 0x8000
        case modifierCalibrationMultiplier = 0x9000
        case modifierReportInterval = 0xA000
        case modifierFrequencyMax = 0xB000
        case modifierPeriodMax = 0xC000
        case modifierChangeSensitivityPercentOfRange = 0xD000
        case modifierChangeSensitivityPercentRelative = 0xE000
        case modifierVendorReserved = 0xF000
        public static let page: UInt16 = 0x0020
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum MedicalInstrumentUsage: UInt16, Sendable {
        case medicalUltrasound = 0x0001
        case vcrOrAcquisition = 0x0020
        case freezeOrThaw = 0x0021
        case clipStore = 0x0022
        case update = 0x0023
        case next = 0x0024
        case save = 0x0025
        case print = 0x0026
        case microphoneEnable = 0x0027
        case cine = 0x0040
        case transmitPower = 0x0041
        case volume = 0x0042
        case focus = 0x0043
        case depth = 0x0044
        case softStepPrimary = 0x0060
        case softStepSecondary = 0x0061
        case depthGainCompensation = 0x0070
        case zoomSelect = 0x0080
        case zoomAdjust = 0x0081
        case spectralDopplerModeSelect = 0x0082
        case spectralDopplerAdjust = 0x0083
        case colorDopplerModeSelect = 0x0084
        case colorDopplerAdjust = 0x0085
        case motionModeSelect = 0x0086
        case motionModeAdjust = 0x0087
        case twoDModeSelect = 0x0088
        case twoDModeAdjust = 0x0089
        case softControlSelect = 0x00A0
        case softControlAdjust = 0x00A1
        public static let page: UInt16 = 0x0040
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum BrailleDisplayUsage: UInt16, Sendable {
        case brailleDisplay = 0x0001
        case brailleRow = 0x0002
        case eightDotBrailleCell = 0x0003
        case sixDotBrailleCell = 0x0004
        case numberOfBrailleCells = 0x0005
        case screenReaderControl = 0x0006
        case screenReaderIdentifier = 0x0007
        case routerSet1 = 0x00FA
        case routerSet2 = 0x00FB
        case routerSet3 = 0x00FC
        case routerKey = 0x0100
        case rowRouterKey = 0x0101
        case brailleButtons = 0x0200
        case brailleKeyboardDot1 = 0x0201
        case brailleKeyboardDot2 = 0x0202
        case brailleKeyboardDot3 = 0x0203
        case brailleKeyboardDot4 = 0x0204
        case brailleKeyboardDot5 = 0x0205
        case brailleKeyboardDot6 = 0x0206
        case brailleKeyboardDot7 = 0x0207
        case brailleKeyboardDot8 = 0x0208
        case brailleKeyboardSpace = 0x0209
        case brailleKeyboardLeftSpace = 0x020A
        case brailleKeyboardRightSpace = 0x020B
        case brailleFaceControls = 0x020C
        case brailleLeftControls = 0x020D
        case brailleRightControls = 0x020E
        case brailleTopControls = 0x020F
        case brailleJoystickCenter = 0x0210
        case brailleJoystickUp = 0x0211
        case brailleJoystickDown = 0x0212
        case brailleJoystickLeft = 0x0213
        case brailleJoystickRight = 0x0214
        case brailleDPadCenter = 0x0215
        case brailleDPadUp = 0x0216
        case brailleDPadDown = 0x0217
        case brailleDPadLeft = 0x0218
        case brailleDPadRight = 0x0219
        case braillePanLeft = 0x021A
        case braillePanRight = 0x021B
        case brailleRockerUp = 0x021C
        case brailleRockerDown = 0x021D
        case brailleRockerPress = 0x021E
        public static let page: UInt16 = 0x0041
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum LightingAndIlluminationUsage: UInt16, Sendable {
        case lampArray = 0x0001
        case lampArrayAttributesReport = 0x0002
        case lampCount = 0x0003
        case boundingBoxWidthInMicrometers = 0x0004
        case boundingBoxHeightInMicrometers = 0x0005
        case boundingBoxDepthInMicrometers = 0x0006
        case lampArrayKind = 0x0007
        case minUpdateIntervalInMicroseconds = 0x0008
        case lampAttributesRequestReport = 0x0020
        case lampId = 0x0021
        case lampAttributesResponseReport = 0x0022
        case positionXInMicrometers = 0x0023
        case positionYInMicrometers = 0x0024
        case positionZInMicrometers = 0x0025
        case lampPurposes = 0x0026
        case updateLatencyInMicroseconds = 0x0027
        case redLevelCount = 0x0028
        case greenLevelCount = 0x0029
        case blueLevelCount = 0x002A
        case intensityLevelCount = 0x002B
        case isProgrammable = 0x002C
        case inputBinding = 0x002D
        case lampMultiUpdateReport = 0x0050
        case redUpdateChannel = 0x0051
        case greenUpdateChannel = 0x0052
        case blueUpdateChannel = 0x0053
        case intensityUpdateChannel = 0x0054
        case lampUpdateFlags = 0x0055
        case lampRangeUpdateReport = 0x0060
        case lampIdStart = 0x0061
        case lampIdEnd = 0x0062
        case lampArrayControlReport = 0x0070
        case autonomousMode = 0x0071
        public static let page: UInt16 = 0x0059
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum MonitorUsage: UInt16, Sendable {
        case monitorControl = 0x0001
        case edidInformation = 0x0002
        case vdifInformation = 0x0003
        case vesaVersion = 0x0004
        public static let page: UInt16 = 0x0080
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum VESAVirtualControlsUsage: UInt16, Sendable {
        case degauss = 0x0001
        case brightness = 0x0010
        case contrast = 0x0012
        case redVideoGain = 0x0016
        case greenVideoGain = 0x0018
        case blueVideoGain = 0x001A
        case focus = 0x001C
        case horizontalPosition = 0x0020
        case horizontalSize = 0x0022
        case horizontalPincushion = 0x0024
        case horizontalPincushionBalance = 0x0026
        case horizontalMisconvergence = 0x0028
        case horizontalLinearity = 0x002A
        case horizontalLinearityBalance = 0x002C
        case verticalPosition = 0x0030
        case verticalSize = 0x0032
        case verticalPincushion = 0x0034
        case verticalPincushionBalance = 0x0036
        case verticalMisconvergence = 0x0038
        case verticalLinearity = 0x003A
        case verticalLinearityBalance = 0x003C
        case parallelogramDistortionKeyBalance = 0x0040
        case trapezoidalDistortionKey = 0x0042
        case tiltRotation = 0x0044
        case topCornerDistortionControl = 0x0046
        case topCornerDistortionBalance = 0x0048
        case bottomCornerDistortionControl = 0x004A
        case bottomCornerDistortionBalance = 0x004C
        case horizontalMoiré = 0x0056
        case verticalMoiré = 0x0058
        case inputLevelSelect = 0x005E
        case inputSourceSelect = 0x0060
        case redVideoBlackLevel = 0x006C
        case greenVideoBlackLevel = 0x006E
        case blueVideoBlackLevel = 0x0070
        case autoSizeCenter = 0x00A2
        case polarityHorizontalSynchronization = 0x00A4
        case polarityVerticalSynchronization = 0x00A6
        case synchronizationType = 0x00A8
        case screenOrientation = 0x00AA
        case horizontalFrequency = 0x00AC
        case verticalFrequency = 0x00AE
        case settings = 0x00B0
        case onScreenDisplay = 0x00CA
        case stereoMode = 0x00D4
        public static let page: UInt16 = 0x0082
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum PowerUsage: UInt16, Sendable {
        case iName = 0x0001
        case presentStatus = 0x0002
        case changedStatus = 0x0003
        case ups = 0x0004
        case powerSupply = 0x0005
        case batterySystem = 0x0010
        case batterySystemId = 0x0011
        case battery = 0x0012
        case batteryId = 0x0013
        case charger = 0x0014
        case chargerId = 0x0015
        case powerConverter = 0x0016
        case powerConverterId = 0x0017
        case outletSystem = 0x0018
        case outletSystemId = 0x0019
        case input = 0x001A
        case inputId = 0x001B
        case output = 0x001C
        case outputId = 0x001D
        case flow = 0x001E
        case flowId = 0x001F
        case outlet = 0x0020
        case outletId = 0x0021
        case gang = 0x0022
        case gangId = 0x0023
        case powerSummary = 0x0024
        case powerSummaryId = 0x0025
        case voltage = 0x0030
        case current = 0x0031
        case frequency = 0x0032
        case apparentPower = 0x0033
        case activePower = 0x0034
        case percentLoad = 0x0035
        case temperature = 0x0036
        case humidity = 0x0037
        case badCount = 0x0038
        case configVoltage = 0x0040
        case configCurrent = 0x0041
        case configFrequency = 0x0042
        case configApparentPower = 0x0043
        case configActivePower = 0x0044
        case configPercentLoad = 0x0045
        case configTemperature = 0x0046
        case configHumidity = 0x0047
        case switchOnControl = 0x0050
        case switchOffControl = 0x0051
        case toggleControl = 0x0052
        case lowVoltageTransfer = 0x0053
        case highVoltageTransfer = 0x0054
        case delayBeforeReboot = 0x0055
        case delayBeforeStartup = 0x0056
        case delayBeforeShutdown = 0x0057
        case test = 0x0058
        case moduleReset = 0x0059
        case audibleAlarmControl = 0x005A
        case present = 0x0060
        case good = 0x0061
        case internalFailure = 0x0062
        case voltagOutOfRange = 0x0063
        case frequencyOutOfRange = 0x0064
        case overload = 0x0065
        case overCharged = 0x0066
        case overTemperature = 0x0067
        case shutdownRequested = 0x0068
        case shutdownImminent = 0x0069
        case switchOnOrOff = 0x006B
        case switchable = 0x006C
        case used = 0x006D
        case boost = 0x006E
        case buck = 0x006F
        case initialized = 0x0070
        case tested = 0x0071
        case awaitingPower = 0x0072
        case communicationLost = 0x0073
        case iManufacturer = 0x00FD
        case iProduct = 0x00FE
        case iSerialNumber = 0x00FF
        public static let page: UInt16 = 0x0084
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum BatterySystemUsage: UInt16, Sendable {
        case smartBatteryBatteryMode = 0x0001
        case smartBatteryBatteryStatus = 0x0002
        case smartBatteryAlarmWarning = 0x0003
        case smartBatteryChargerMode = 0x0004
        case smartBatteryChargerStatus = 0x0005
        case smartBatteryChargerSpecInfo = 0x0006
        case smartBatterySelectorState = 0x0007
        case smartBatterySelectorPresets = 0x0008
        case smartBatterySelectorInfo = 0x0009
        case optionalManufacturingFunction1 = 0x0010
        case optionalManufacturingFunction2 = 0x0011
        case optionalManufacturingFunction3 = 0x0012
        case optionalManufacturingFunction4 = 0x0013
        case optionalManufacturingFunction5 = 0x0014
        case connectionToSMBus = 0x0015
        case outputConnection = 0x0016
        case chargerConnection = 0x0017
        case batteryInsertion = 0x0018
        case useNext = 0x0019
        case okToUse = 0x001A
        case batterySupported = 0x001B
        case selectorRevision = 0x001C
        case chargingIndicator = 0x001D
        case manufacturerAccess = 0x0028
        case remainingCapacityLimit = 0x0029
        case remainingTimeLimit = 0x002A
        case atRate = 0x002B
        case capacityMode = 0x002C
        case broadcastToCharger = 0x002D
        case primaryBattery = 0x002E
        case chargeController = 0x002F
        case terminateCharge = 0x0040
        case terminateDischarge = 0x0041
        case belowRemainingCapacityLimit = 0x0042
        case remainingTimeLimitExpired = 0x0043
        case charging = 0x0044
        case discharging = 0x0045
        case fullyCharged = 0x0046
        case fullyDischarged = 0x0047
        case conditioningFlag = 0x0048
        case atRateOK = 0x0049
        case smartBatteryErrorCode = 0x004A
        case needReplacement = 0x004B
        case atRateTimeToFull = 0x0060
        case atRateTimeToEmpty = 0x0061
        case averageCurrent = 0x0062
        case maxError = 0x0063
        case relativeStateOfCharge = 0x0064
        case absoluteStateOfCharge = 0x0065
        case remainingCapacity = 0x0066
        case fullChargeCapacity = 0x0067
        case runTimeToEmpty = 0x0068
        case averageTimeToEmpty = 0x0069
        case averageTimeToFull = 0x006A
        case cycleCount = 0x006B
        case batteryPackModelLevel = 0x0080
        case internalChargeController = 0x0081
        case primaryBatterySupport = 0x0082
        case designCapacity = 0x0083
        case specificationInfo = 0x0084
        case manufactureDate = 0x0085
        case serialNumber = 0x0086
        case iManufacturerName = 0x0087
        case iDeviceName = 0x0088
        case iDeviceChemistry = 0x0089
        case manufacturerData = 0x008A
        case rechargable = 0x008B
        case warningCapacityLimit = 0x008C
        case capacityGranularity1 = 0x008D
        case capacityGranularity2 = 0x008E
        case ioemInformation = 0x008F
        case inhibitCharge = 0x00C0
        case enablePolling = 0x00C1
        case resetToZero = 0x00C2
        case acPresent = 0x00D0
        case batteryPresent = 0x00D1
        case powerFail = 0x00D2
        case alarmInhibited = 0x00D3
        case thermistorUnderRange = 0x00D4
        case thermistorHot = 0x00D5
        case thermistorCold = 0x00D6
        case thermistorOverRange = 0x00D7
        case voltageOutOfRange = 0x00D8
        case currentOutOfRange = 0x00D9
        case currentNotRegulated = 0x00DA
        case voltageNotRegulated = 0x00DB
        case masterMode = 0x00DC
        case chargerSelectorSupport = 0x00F0
        case chargerSpec = 0x00F1
        case level2 = 0x00F2
        case level3 = 0x00F3
        public static let page: UInt16 = 0x0085
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum BarcodeScannerUsage: UInt16, Sendable {
        case barcodeBadgeReader = 0x0001
        case barcodeScanner = 0x0002
        case dumbBarCodeScanner = 0x0003
        case cordlessScannerBase = 0x0004
        case barCodeScannerCradle = 0x0005
        case attributeReport = 0x0010
        case settingsReport = 0x0011
        case scannedDataReport = 0x0012
        case rawScannedDataReport = 0x0013
        case triggerReport = 0x0014
        case statusReport = 0x0015
        case upcOrEANControlReport = 0x0016
        case ean2Of3LabelControlReport = 0x0017
        case code39ControlReport = 0x0018
        case interleaved2Of5ControlReport = 0x0019
        case standard2Of5ControlReport = 0x001A
        case msiPlesseyControlReport = 0x001B
        case codabarControlReport = 0x001C
        case code128ControlReport = 0x001D
        case miscellaneous1DControlReport = 0x001E
        case controlReport2D = 0x001F
        case aimingOrPointerMode = 0x0030
        case barCodePresentSensor = 0x0031
        case class1ALaser = 0x0032
        case class2Laser = 0x0033
        case heaterPresent = 0x0034
        case contactScanner = 0x0035
        case electronicArticleSurveillanceNotification = 0x0036
        case constantElectronicArticleSurveillance = 0x0037
        case errorIndication = 0x0038
        case fixedBeeper = 0x0039
        case goodDecodeIndication = 0x003A
        case handsFreeScanning = 0x003B
        case intrinsicallySafe = 0x003C
        case klasseEinsLaser = 0x003D
        case longRangeScanner = 0x003E
        case mirrorSpeedControl = 0x003F
        case notOnFileIndication = 0x0040
        case programmableBeeper = 0x0041
        case triggerless = 0x0042
        case wand = 0x0043
        case waterResistant = 0x0044
        case multiRangeScanner = 0x0045
        case proximitySensor = 0x0046
        case fragmentDecoding = 0x004D
        case scannerReadConfidence = 0x004E
        case dataPrefix = 0x004F
        case prefixAIMI = 0x0050
        case prefixNone = 0x0051
        case prefixProprietary = 0x0052
        case activeTime = 0x0055
        case aimingLaserPattern = 0x0056
        case barCodePresent = 0x0057
        case beeperState = 0x0058
        case laserOnTime = 0x0059
        case laserState = 0x005A
        case lockoutTime = 0x005B
        case motorState = 0x005C
        case motorTimeout = 0x005D
        case powerOnResetScanner = 0x005E
        case preventReadOfBarcodes = 0x005F
        case initiateBarcodeRead = 0x0060
        case triggerState = 0x0061
        case triggerMode = 0x0062
        case triggerModeBlinkingLaserOn = 0x0063
        case triggerModeContinuousLaserOn = 0x0064
        case triggerModeLaserOnWhilePulled = 0x0065
        case triggerModeLaserStaysOnAfterRelease = 0x0066
        case commitParametersToNVM = 0x006D
        case parameterScanning = 0x006E
        case parametersChanged = 0x006F
        case setParameterDefaultValues = 0x0070
        case scannerInCradle = 0x0075
        case scannerInRange = 0x0076
        case aimDuration = 0x007A
        case goodReadLampDuration = 0x007B
        case goodReadLampIntensity = 0x007C
        case goodReadLED = 0x007D
        case goodReadToneFrequency = 0x007E
        case goodReadToneLength = 0x007F
        case goodReadToneVolume = 0x0080
        case noReadMessage = 0x0082
        case notOnFileVolume = 0x0083
        case powerupBeep = 0x0084
        case soundErrorBeep = 0x0085
        case soundGoodReadBeep = 0x0086
        case soundNotOnFileBeep = 0x0087
        case goodReadWhenToWrite = 0x0088
        case grwtiAfterDecode = 0x0089
        case grwtiBeepOrLampAfterTransmit = 0x008A
        case grwtiNoBeepOrLampUseAtAll = 0x008B
        case booklandEAN = 0x0091
        case convertEAN8To13Type = 0x0092
        case convertUPCAToEAN13 = 0x0093
        case convertUPCEToA = 0x0094
        case ean13 = 0x0095
        case ean8 = 0x0096
        case ean99128Mandatory = 0x0097
        case ean99P5Or128Optional = 0x0098
        case enableEANTwoLabel = 0x0099
        case upcOrEAN = 0x009A
        case upcOrEANCouponCode = 0x009B
        case upcOrEANPeriodicals = 0x009C
        case upcA = 0x009D
        case upcAWith128Mandatory = 0x009E
        case upcAWith128Optional = 0x009F
        case upcAWithP5Optional = 0x00A0
        case upcE = 0x00A1
        case upcE1 = 0x00A2
        case periodical = 0x00A9
        case periodicalAutoDiscriminatePlus2 = 0x00AA
        case periodicalOnlyDecodeWithPlus2 = 0x00AB
        case periodicalIgnorePlus2 = 0x00AC
        case periodicalAutoDiscriminatePlus5 = 0x00AD
        case periodicalOnlyDecodeWithPlus5 = 0x00AE
        case periodicalIgnorePlus5 = 0x00AF
        case check = 0x00B0
        case checkDisablePrice = 0x00B1
        case checkEnable4DigitPrice = 0x00B2
        case checkEnable5DigitPrice = 0x00B3
        case checkEnableEuropean4DigitPrice = 0x00B4
        case checkEnableEuropean5DigitPrice = 0x00B5
        case eanTwoLabel = 0x00B7
        case eanThreeLabel = 0x00B8
        case ean8FlagDigit1 = 0x00B9
        case ean8FlagDigit2 = 0x00BA
        case ean8FlagDigit3 = 0x00BB
        case ean13FlagDigit1 = 0x00BC
        case ean13FlagDigit2 = 0x00BD
        case ean13FlagDigit3 = 0x00BE
        case addEAN2Of3LabelDefinition = 0x00BF
        case clearAllEAN2Of3LabelDefinitions = 0x00C0
        case codabar = 0x00C3
        case code128 = 0x00C4
        case code39 = 0x00C7
        case code93 = 0x00C8
        case fullASCIIConversion = 0x00C9
        case interleaved2Of5 = 0x00CA
        case italianPharmacyCode = 0x00CB
        case msiOrPlessey = 0x00CC
        case standard2Of5IATA = 0x00CD
        case standard2Of5 = 0x00CE
        case transmitStartOrStop = 0x00D3
        case triOptic = 0x00D4
        case uccOrEAN128 = 0x00D5
        case checkDigit = 0x00D6
        case checkDigitDisable = 0x00D7
        case checkDigitEnableInterleaved2Of5OPCC = 0x00D8
        case checkDigitEnableInterleaved2Of5USS = 0x00D9
        case checkDigitEnableStandard2Of5OPCC = 0x00DA
        case checkDigitEnableStandard2Of5USS = 0x00DB
        case checkDigitEnableOneMSIPlessey = 0x00DC
        case checkDigitEnableTwoMSIPlessey = 0x00DD
        case checkDigitCodabarEnable = 0x00DE
        case checkDigitCode39Enable = 0x00DF
        case transmitCheckDigit = 0x00F0
        case disableCheckDigitTransmit = 0x00F1
        case enableCheckDigitTransmit = 0x00F2
        case symbologyIdentifier1 = 0x00FB
        case symbologyIdentifier2 = 0x00FC
        case symbologyIdentifier3 = 0x00FD
        case decodedData = 0x00FE
        case decodeDataContinued = 0x00FF
        case barSpaceData = 0x0100
        case scannerDataAccuracy = 0x0101
        case rawDataPolarity = 0x0102
        case polarityInvertedBarCode = 0x0103
        case polarityNormalBarCode = 0x0104
        case minimumLengthToDecode = 0x0106
        case maximumLengthToDecode = 0x0107
        case discreteLengthToDecode1 = 0x0108
        case discreteLengthToDecode2 = 0x0109
        case dataLengthMethod = 0x010A
        case dlMethodReadAny = 0x010B
        case dlMethodCheckInRange = 0x010C
        case dlMethodCheckForDiscrete = 0x010D
        case aztecCode = 0x0110
        case bc412 = 0x0111
        case channelCode = 0x0112
        case code16 = 0x0113
        case code32 = 0x0114
        case code49 = 0x0115
        case codeOne = 0x0116
        case colorcode = 0x0117
        case dataMatrix = 0x0118
        case maxiCode = 0x0119
        case microPDF = 0x011A
        case pdf417 = 0x011B
        case posiCode = 0x011C
        case qrCode = 0x011D
        case superCode = 0x011E
        case ultraCode = 0x011F
        case usd5SlugCode = 0x0120
        case veriCode = 0x0121
        public static let page: UInt16 = 0x008C
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum ScalesUsage: UInt16, Sendable {
        case scales = 0x0001
        case scaleDevice = 0x0020
        case scaleClass = 0x0021
        case scaleClassIMetric = 0x0022
        case scaleClassIIMetric = 0x0023
        case scaleClassIIIMetric = 0x0024
        case scaleClassIIILMetric = 0x0025
        case scaleClassIVMetric = 0x0026
        case scaleClassIIIEnglish = 0x0027
        case scaleClassIIILEnglish = 0x0028
        case scaleClassIVEnglish = 0x0029
        case scaleClassGeneric = 0x002A
        case scaleAttributeReport = 0x0030
        case scaleControlReport = 0x0031
        case scaleDataReport = 0x0032
        case scaleStatusReport = 0x0033
        case scaleWeightLimitReport = 0x0034
        case scaleStatisticsReport = 0x0035
        case dataWeight = 0x0040
        case dataScaling = 0x0041
        case weightUnit = 0x0050
        case weightUnitMilligram = 0x0051
        case weightUnitGram = 0x0052
        case weightUnitKilogram = 0x0053
        case weightUnitCarats = 0x0054
        case weightUnitTaels = 0x0055
        case weightUnitGrains = 0x0056
        case weightUnitPennyweights = 0x0057
        case weightUnitMetricTon = 0x0058
        case weightUnitAvoirTon = 0x0059
        case weightUnitTroyOunce = 0x005A
        case weightUnitOunce = 0x005B
        case weightUnitPound = 0x005C
        case calibrationCount = 0x0060
        case reZeroCount = 0x0061
        case scaleStatus = 0x0070
        case scaleStatusFault = 0x0071
        case scaleStatusStableAtCenterOfZero = 0x0072
        case scaleStatusInMotion = 0x0073
        case scaleStatusWeightStable = 0x0074
        case scaleStatusUnderZero = 0x0075
        case scaleStatusOverWeightLimit = 0x0076
        case scaleStatusRequiresCalibration = 0x0077
        case scaleStatusRequiresRezeroing = 0x0078
        case zeroScale = 0x0080
        case enforcedZeroReturn = 0x0081
        public static let page: UInt16 = 0x008D
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum MagneticStripeReaderUsage: UInt16, Sendable {
        case msrDeviceReadOnly = 0x0001
        case track1Length = 0x0011
        case track2Length = 0x0012
        case track3Length = 0x0013
        case trackJISLength = 0x0014
        case trackData = 0x0020
        case track1Data = 0x0021
        case track2Data = 0x0022
        case track3Data = 0x0023
        case trackJISData = 0x0024
        public static let page: UInt16 = 0x008E
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum CameraControlUsage: UInt16, Sendable {
        case cameraAutoFocus = 0x0020
        case cameraShutter = 0x0021
        public static let page: UInt16 = 0x0090
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum ArcadeUsage: UInt16, Sendable {
        case generalPurposeIOCard = 0x0001
        case coinDoor = 0x0002
        case watchdogTimer = 0x0003
        case generalPurposeAnalogInputState = 0x0030
        case generalPurposeDigitalInputState = 0x0031
        case generalPurposeOpticalInputState = 0x0032
        case generalPurposeDigitalOutputState = 0x0033
        case numberOfCoinDoors = 0x0034
        case coinDrawerDropCount = 0x0035
        case coinDrawerStart = 0x0036
        case coinDrawerService = 0x0037
        case coinDrawerTilt = 0x0038
        case coinDoorTest = 0x0039
        case coinDoorLockout = 0x0040
        case watchdogTimeout = 0x0041
        case watchdogAction = 0x0042
        case watchdogReboot = 0x0043
        case watchdogRestart = 0x0044
        case alarmInput = 0x0045
        case coinDoorCounter = 0x0046
        case ioDirectionMapping = 0x0047
        case setIODirectionMapping = 0x0048
        case extendedOpticalInputState = 0x0049
        case pinPadInputState = 0x004A
        case pinPadStatus = 0x004B
        case pinPadOutput = 0x004C
        case pinPadCommand = 0x004D
        public static let page: UInt16 = 0x0091
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum FIDOAllianceUsage: UInt16, Sendable {
        case u2fAuthenticatorDevice = 0x0001
        case inputReportData = 0x0020
        case outputReportData = 0x0021
        public static let page: UInt16 = 0xF1D0
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum ButtonUsage: Sendable {
        public static let page: UInt16 = 0x0009
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum OrdinalUsage: Sendable {
        public static let page: UInt16 = 0x000A
    }
}

@available(macOS 15.0, *)
extension HIDUsage {
    public enum MonitorEnumeratedUsage: Sendable {
        public static let page: UInt16 = 0x0081
    }
}

@available(macOS 15, *)
public enum HIDUsage: Hashable, Sendable {
    case genericDesktop(HIDUsage.GenericDesktopUsage?)
    case simulationControls(HIDUsage.SimulationControlsUsage?)
    case vrControls(HIDUsage.VRControlsUsage?)
    case sportControls(HIDUsage.SportControlsUsage?)
    case gameControls(HIDUsage.GameControlsUsage?)
    case genericDeviceControls(HIDUsage.GenericDeviceControlsUsage?)
    case keyboardOrKeypad(HIDUsage.KeyboardOrKeypadUsage?)
    case led(HIDUsage.LEDUsage?)
    case button(UInt16?)
    case ordinal(UInt16?)
    case telephonyDevice(HIDUsage.TelephonyDeviceUsage?)
    case consumer(HIDUsage.ConsumerUsage?)
    case digitizers(HIDUsage.DigitizersUsage?)
    case haptics(HIDUsage.HapticsUsage?)
    case physicalInputDevice(HIDUsage.PhysicalInputDeviceUsage?)
    case soc(HIDUsage.SOCUsage?)
    case eyeAndHeadTrackers(HIDUsage.EyeAndHeadTrackersUsage?)
    case auxiliaryDisplay(HIDUsage.AuxiliaryDisplayUsage?)
    case sensors(HIDUsage.SensorsUsage?)
    case medicalInstrument(HIDUsage.MedicalInstrumentUsage?)
    case brailleDisplay(HIDUsage.BrailleDisplayUsage?)
    case lightingAndIllumination(HIDUsage.LightingAndIlluminationUsage?)
    case monitor(HIDUsage.MonitorUsage?)
    case monitorEnumerated(UInt16?)
    case vesaVirtualControls(HIDUsage.VESAVirtualControlsUsage?)
    case power(HIDUsage.PowerUsage?)
    case batterySystem(HIDUsage.BatterySystemUsage?)
    case barcodeScanner(HIDUsage.BarcodeScannerUsage?)
    case scales(HIDUsage.ScalesUsage?)
    case magneticStripeReader(HIDUsage.MagneticStripeReaderUsage?)
    case cameraControl(HIDUsage.CameraControlUsage?)
    case arcade(HIDUsage.ArcadeUsage?)
    case fidoAlliance(HIDUsage.FIDOAllianceUsage?)
    case generic(UInt16, UInt16?)

    /// a página de uso (HID Usage Page)
    public var page: UInt16 {
        switch self {
        case .genericDesktop: return HIDUsage.GenericDesktopUsage.page
        case .simulationControls: return HIDUsage.SimulationControlsUsage.page
        case .vrControls: return HIDUsage.VRControlsUsage.page
        case .sportControls: return HIDUsage.SportControlsUsage.page
        case .gameControls: return HIDUsage.GameControlsUsage.page
        case .genericDeviceControls: return HIDUsage.GenericDeviceControlsUsage.page
        case .keyboardOrKeypad: return HIDUsage.KeyboardOrKeypadUsage.page
        case .led: return HIDUsage.LEDUsage.page
        case .button: return HIDUsage.ButtonUsage.page
        case .ordinal: return HIDUsage.OrdinalUsage.page
        case .telephonyDevice: return HIDUsage.TelephonyDeviceUsage.page
        case .consumer: return HIDUsage.ConsumerUsage.page
        case .digitizers: return HIDUsage.DigitizersUsage.page
        case .haptics: return HIDUsage.HapticsUsage.page
        case .physicalInputDevice: return HIDUsage.PhysicalInputDeviceUsage.page
        case .soc: return HIDUsage.SOCUsage.page
        case .eyeAndHeadTrackers: return HIDUsage.EyeAndHeadTrackersUsage.page
        case .auxiliaryDisplay: return HIDUsage.AuxiliaryDisplayUsage.page
        case .sensors: return HIDUsage.SensorsUsage.page
        case .medicalInstrument: return HIDUsage.MedicalInstrumentUsage.page
        case .brailleDisplay: return HIDUsage.BrailleDisplayUsage.page
        case .lightingAndIllumination: return HIDUsage.LightingAndIlluminationUsage.page
        case .monitor: return HIDUsage.MonitorUsage.page
        case .monitorEnumerated: return HIDUsage.MonitorEnumeratedUsage.page
        case .vesaVirtualControls: return HIDUsage.VESAVirtualControlsUsage.page
        case .power: return HIDUsage.PowerUsage.page
        case .batterySystem: return HIDUsage.BatterySystemUsage.page
        case .barcodeScanner: return HIDUsage.BarcodeScannerUsage.page
        case .scales: return HIDUsage.ScalesUsage.page
        case .magneticStripeReader: return HIDUsage.MagneticStripeReaderUsage.page
        case .cameraControl: return HIDUsage.CameraControlUsage.page
        case .arcade: return HIDUsage.ArcadeUsage.page
        case .fidoAlliance: return HIDUsage.FIDOAllianceUsage.page
        case .generic(let p, _): return p
        }
    }

    /// o uso dentro da página; nil = a página inteira
    public var usage: UInt16? {
        switch self {
        case .genericDesktop(let u): return u?.rawValue
        case .simulationControls(let u): return u?.rawValue
        case .vrControls(let u): return u?.rawValue
        case .sportControls(let u): return u?.rawValue
        case .gameControls(let u): return u?.rawValue
        case .genericDeviceControls(let u): return u?.rawValue
        case .keyboardOrKeypad(let u): return u?.rawValue
        case .led(let u): return u?.rawValue
        case .button(let u): return u
        case .ordinal(let u): return u
        case .telephonyDevice(let u): return u?.rawValue
        case .consumer(let u): return u?.rawValue
        case .digitizers(let u): return u?.rawValue
        case .haptics(let u): return u?.rawValue
        case .physicalInputDevice(let u): return u?.rawValue
        case .soc(let u): return u?.rawValue
        case .eyeAndHeadTrackers(let u): return u?.rawValue
        case .auxiliaryDisplay(let u): return u?.rawValue
        case .sensors(let u): return u?.rawValue
        case .medicalInstrument(let u): return u?.rawValue
        case .brailleDisplay(let u): return u?.rawValue
        case .lightingAndIllumination(let u): return u?.rawValue
        case .monitor(let u): return u?.rawValue
        case .monitorEnumerated(let u): return u
        case .vesaVirtualControls(let u): return u?.rawValue
        case .power(let u): return u?.rawValue
        case .batterySystem(let u): return u?.rawValue
        case .barcodeScanner(let u): return u?.rawValue
        case .scales(let u): return u?.rawValue
        case .magneticStripeReader(let u): return u?.rawValue
        case .cameraControl(let u): return u?.rawValue
        case .arcade(let u): return u?.rawValue
        case .fidoAlliance(let u): return u?.rawValue
        case .generic(_, let u): return u
        }
    }

    /// o caso da página conhecida; um uso que a tabela da página não tem (ou uma página desconhecida) vira .generic
    public init(page: UInt16, usage: UInt16?) {
        switch page {
        case HIDUsage.GenericDesktopUsage.page:
            if let usage { if let u = HIDUsage.GenericDesktopUsage(rawValue: usage) { self = .genericDesktop(u) } else { self = .generic(page, usage) } }
            else { self = .genericDesktop(nil) }
        case HIDUsage.SimulationControlsUsage.page:
            if let usage { if let u = HIDUsage.SimulationControlsUsage(rawValue: usage) { self = .simulationControls(u) } else { self = .generic(page, usage) } }
            else { self = .simulationControls(nil) }
        case HIDUsage.VRControlsUsage.page:
            if let usage { if let u = HIDUsage.VRControlsUsage(rawValue: usage) { self = .vrControls(u) } else { self = .generic(page, usage) } }
            else { self = .vrControls(nil) }
        case HIDUsage.SportControlsUsage.page:
            if let usage { if let u = HIDUsage.SportControlsUsage(rawValue: usage) { self = .sportControls(u) } else { self = .generic(page, usage) } }
            else { self = .sportControls(nil) }
        case HIDUsage.GameControlsUsage.page:
            if let usage { if let u = HIDUsage.GameControlsUsage(rawValue: usage) { self = .gameControls(u) } else { self = .generic(page, usage) } }
            else { self = .gameControls(nil) }
        case HIDUsage.GenericDeviceControlsUsage.page:
            if let usage { if let u = HIDUsage.GenericDeviceControlsUsage(rawValue: usage) { self = .genericDeviceControls(u) } else { self = .generic(page, usage) } }
            else { self = .genericDeviceControls(nil) }
        case HIDUsage.KeyboardOrKeypadUsage.page:
            if let usage { if let u = HIDUsage.KeyboardOrKeypadUsage(rawValue: usage) { self = .keyboardOrKeypad(u) } else { self = .generic(page, usage) } }
            else { self = .keyboardOrKeypad(nil) }
        case HIDUsage.LEDUsage.page:
            if let usage { if let u = HIDUsage.LEDUsage(rawValue: usage) { self = .led(u) } else { self = .generic(page, usage) } }
            else { self = .led(nil) }
        case HIDUsage.ButtonUsage.page: self = .button(usage)
        case HIDUsage.OrdinalUsage.page: self = .ordinal(usage)
        case HIDUsage.TelephonyDeviceUsage.page:
            if let usage { if let u = HIDUsage.TelephonyDeviceUsage(rawValue: usage) { self = .telephonyDevice(u) } else { self = .generic(page, usage) } }
            else { self = .telephonyDevice(nil) }
        case HIDUsage.ConsumerUsage.page:
            if let usage { if let u = HIDUsage.ConsumerUsage(rawValue: usage) { self = .consumer(u) } else { self = .generic(page, usage) } }
            else { self = .consumer(nil) }
        case HIDUsage.DigitizersUsage.page:
            if let usage { if let u = HIDUsage.DigitizersUsage(rawValue: usage) { self = .digitizers(u) } else { self = .generic(page, usage) } }
            else { self = .digitizers(nil) }
        case HIDUsage.HapticsUsage.page:
            if let usage { if let u = HIDUsage.HapticsUsage(rawValue: usage) { self = .haptics(u) } else { self = .generic(page, usage) } }
            else { self = .haptics(nil) }
        case HIDUsage.PhysicalInputDeviceUsage.page:
            if let usage { if let u = HIDUsage.PhysicalInputDeviceUsage(rawValue: usage) { self = .physicalInputDevice(u) } else { self = .generic(page, usage) } }
            else { self = .physicalInputDevice(nil) }
        case HIDUsage.SOCUsage.page:
            if let usage { if let u = HIDUsage.SOCUsage(rawValue: usage) { self = .soc(u) } else { self = .generic(page, usage) } }
            else { self = .soc(nil) }
        case HIDUsage.EyeAndHeadTrackersUsage.page:
            if let usage { if let u = HIDUsage.EyeAndHeadTrackersUsage(rawValue: usage) { self = .eyeAndHeadTrackers(u) } else { self = .generic(page, usage) } }
            else { self = .eyeAndHeadTrackers(nil) }
        case HIDUsage.AuxiliaryDisplayUsage.page:
            if let usage { if let u = HIDUsage.AuxiliaryDisplayUsage(rawValue: usage) { self = .auxiliaryDisplay(u) } else { self = .generic(page, usage) } }
            else { self = .auxiliaryDisplay(nil) }
        case HIDUsage.SensorsUsage.page:
            if let usage { if let u = HIDUsage.SensorsUsage(rawValue: usage) { self = .sensors(u) } else { self = .generic(page, usage) } }
            else { self = .sensors(nil) }
        case HIDUsage.MedicalInstrumentUsage.page:
            if let usage { if let u = HIDUsage.MedicalInstrumentUsage(rawValue: usage) { self = .medicalInstrument(u) } else { self = .generic(page, usage) } }
            else { self = .medicalInstrument(nil) }
        case HIDUsage.BrailleDisplayUsage.page:
            if let usage { if let u = HIDUsage.BrailleDisplayUsage(rawValue: usage) { self = .brailleDisplay(u) } else { self = .generic(page, usage) } }
            else { self = .brailleDisplay(nil) }
        case HIDUsage.LightingAndIlluminationUsage.page:
            if let usage { if let u = HIDUsage.LightingAndIlluminationUsage(rawValue: usage) { self = .lightingAndIllumination(u) } else { self = .generic(page, usage) } }
            else { self = .lightingAndIllumination(nil) }
        case HIDUsage.MonitorUsage.page:
            if let usage { if let u = HIDUsage.MonitorUsage(rawValue: usage) { self = .monitor(u) } else { self = .generic(page, usage) } }
            else { self = .monitor(nil) }
        case HIDUsage.MonitorEnumeratedUsage.page: self = .monitorEnumerated(usage)
        case HIDUsage.VESAVirtualControlsUsage.page:
            if let usage { if let u = HIDUsage.VESAVirtualControlsUsage(rawValue: usage) { self = .vesaVirtualControls(u) } else { self = .generic(page, usage) } }
            else { self = .vesaVirtualControls(nil) }
        case HIDUsage.PowerUsage.page:
            if let usage { if let u = HIDUsage.PowerUsage(rawValue: usage) { self = .power(u) } else { self = .generic(page, usage) } }
            else { self = .power(nil) }
        case HIDUsage.BatterySystemUsage.page:
            if let usage { if let u = HIDUsage.BatterySystemUsage(rawValue: usage) { self = .batterySystem(u) } else { self = .generic(page, usage) } }
            else { self = .batterySystem(nil) }
        case HIDUsage.BarcodeScannerUsage.page:
            if let usage { if let u = HIDUsage.BarcodeScannerUsage(rawValue: usage) { self = .barcodeScanner(u) } else { self = .generic(page, usage) } }
            else { self = .barcodeScanner(nil) }
        case HIDUsage.ScalesUsage.page:
            if let usage { if let u = HIDUsage.ScalesUsage(rawValue: usage) { self = .scales(u) } else { self = .generic(page, usage) } }
            else { self = .scales(nil) }
        case HIDUsage.MagneticStripeReaderUsage.page:
            if let usage { if let u = HIDUsage.MagneticStripeReaderUsage(rawValue: usage) { self = .magneticStripeReader(u) } else { self = .generic(page, usage) } }
            else { self = .magneticStripeReader(nil) }
        case HIDUsage.CameraControlUsage.page:
            if let usage { if let u = HIDUsage.CameraControlUsage(rawValue: usage) { self = .cameraControl(u) } else { self = .generic(page, usage) } }
            else { self = .cameraControl(nil) }
        case HIDUsage.ArcadeUsage.page:
            if let usage { if let u = HIDUsage.ArcadeUsage(rawValue: usage) { self = .arcade(u) } else { self = .generic(page, usage) } }
            else { self = .arcade(nil) }
        case HIDUsage.FIDOAllianceUsage.page:
            if let usage { if let u = HIDUsage.FIDOAllianceUsage(rawValue: usage) { self = .fidoAlliance(u) } else { self = .generic(page, usage) } }
            else { self = .fidoAlliance(nil) }
        default: self = .generic(page, usage)
        }
    }

    public static func == (lhs: HIDUsage, rhs: HIDUsage) -> Bool {
        lhs.page == rhs.page && lhs.usage == rhs.usage
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(page)
        hasher.combine(usage)
    }
}

@available(macOS 15, *)
extension HIDUsage: CustomStringConvertible {
    public var description: String {
        if let u = usage { return "CoreHID.HIDUsage(page: \(page), usage: \(u))" }
        return "CoreHID.HIDUsage(page: \(page))"
    }
}
