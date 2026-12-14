// mOS — AppIntents, onda 9: os esquemas de domínio (AppSchema e o AssistantSchemas antigo) com que o app declara que
// um intent, uma entidade ou um enum segue um esquema do sistema (".photos.openAsset", ".mail.sendDraft"...). Cada
// esquema é só o identificador do esquema do sistema; no macOS a Siri e o Apple Intelligence o usam para entender o
// app, aqui o identificador fica guardado no valor (_identificador). Os protocolos de marcação e os nomes seguem a
// interface pública do SDK.

/// o identificador guardado num valor de esquema (AppSchema.Intent, AssistantSchemas.IntentSchema...)
func _mosIdentificadorDoEsquema<T>(_ s: T) -> String {
    for c in Mirror(reflecting: s).children where c.label == "_identificador" {
        if let v = c.value as? String { return v }
    }
    return String(describing: T.self)
}

// #0
extension AppSchema {
  @_marker public protocol AssistantIntent : AppSchema.Kind {
  }
}
// #1
extension AppSchema.Intent : AppSchema.AssistantIntent {
}
// #2
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var assistant: some AppSchema.AssistantIntent {
    get {
        AppSchema.Intent("assistant")
    }
  }
}
// #3
extension AppSchema.AssistantIntent {
  @_alwaysEmitIntoClient public var activate: some AppSchemaIntent {
    get {
        AppSchema.Intent("ActivateAssistantIntent")
    }
  }
}
// #4
extension AppSchema {
  @_marker public protocol AudioIntent : AppSchema.Kind {
  }
}
// #5
extension AppSchema.Intent : AppSchema.AudioIntent {
}
// #6
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var audio: some AppSchema.AudioIntent {
    get {
        AppSchema.Intent("audio")
    }
  }
}
// #7
extension AppSchema.AudioIntent {
  @_alwaysEmitIntoClient public var addToLibrary: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddAudioToLibraryIntent")
    }
  }
  @_alwaysEmitIntoClient public var addToPlaylist: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddAudioToPlaylistIntent")
    }
  }
  @_alwaysEmitIntoClient public var createStation: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateStationIntent")
    }
  }
  @_alwaysEmitIntoClient public var playAudio: some AppSchemaIntent {
    get {
        AppSchema.Intent("PlayAudioIntent")
    }
  }
  @_alwaysEmitIntoClient public var recognizeAudio: some AppSchemaIntent {
    get {
        AppSchema.Intent("RecognizeAudioIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateAudioAffinity: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateAudioAffinityIntent")
    }
  }
  @_alwaysEmitIntoClient public var warmupAudioQueue: some AppSchemaIntent {
    get {
        AppSchema.Intent("WarmupAudioQueueIntent")
    }
  }
}
// #8
extension AppSchema {
  @_marker public protocol AudioEntity : AppSchema.Kind {
  }
}
// #9
extension AppSchema.Entity : AppSchema.AudioEntity {
}
// #10
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var audio: some AppSchema.AudioEntity {
    get {
        AppSchema.Entity("audio")
    }
  }
}
// #11
extension AppSchema.AudioEntity {
  @_alwaysEmitIntoClient public var album: some AppSchemaEntity {
    get {
        AppSchema.Entity("AlbumEntity")
    }
  }
  @_alwaysEmitIntoClient public var algorithmicRadioStation: some AppSchemaEntity {
    get {
        AppSchema.Entity("AlgorithmicRadioStationEntity")
    }
  }
  @_alwaysEmitIntoClient public var ambientSound: some AppSchemaEntity {
    get {
        AppSchema.Entity("AmbientSoundEntity")
    }
  }
  @_alwaysEmitIntoClient public var artist: some AppSchemaEntity {
    get {
        AppSchema.Entity("ArtistEntity")
    }
  }
  @_alwaysEmitIntoClient public var audiobook: some AppSchemaEntity {
    get {
        AppSchema.Entity("MediaBookEntity")
    }
  }
  @_alwaysEmitIntoClient public var classicalMusicRecording: some AppSchemaEntity {
    get {
        AppSchema.Entity("ClassicalMusicRecordingEntity")
    }
  }
  @_alwaysEmitIntoClient public var liveRadioStation: some AppSchemaEntity {
    get {
        AppSchema.Entity("LiveRadioStationEntity")
    }
  }
  @_alwaysEmitIntoClient public var newsBrief: some AppSchemaEntity {
    get {
        AppSchema.Entity("NewsBriefEntity")
    }
  }
  @_alwaysEmitIntoClient public var newsProvider: some AppSchemaEntity {
    get {
        AppSchema.Entity("NewsProviderEntity")
    }
  }
  @_alwaysEmitIntoClient public var playlist: some AppSchemaEntity {
    get {
        AppSchema.Entity("PlaylistEntity")
    }
  }
  @_alwaysEmitIntoClient public var podcastCollection: some AppSchemaEntity {
    get {
        AppSchema.Entity("PodcastCollectionEntity")
    }
  }
  @_alwaysEmitIntoClient public var podcastEpisode: some AppSchemaEntity {
    get {
        AppSchema.Entity("PodcastEpisodeEntity")
    }
  }
  @_alwaysEmitIntoClient public var podcastShow: some AppSchemaEntity {
    get {
        AppSchema.Entity("PodcastShowEntity")
    }
  }
  @_alwaysEmitIntoClient public var radioShow: some AppSchemaEntity {
    get {
        AppSchema.Entity("RadioShowEntity")
    }
  }
  @_alwaysEmitIntoClient public var radioShowEpisode: some AppSchemaEntity {
    get {
        AppSchema.Entity("RadioShowEpisodeEntity")
    }
  }
  @_alwaysEmitIntoClient public var song: some AppSchemaEntity {
    get {
        AppSchema.Entity("SongEntity")
    }
  }
  @_alwaysEmitIntoClient public var songCollection: some AppSchemaEntity {
    get {
        AppSchema.Entity("SongCollectionEntity")
    }
  }
  @_alwaysEmitIntoClient public var warmupAudioQueueResult: some AppSchemaEntity {
    get {
        AppSchema.Entity("WarmupAudioQueueResult")
    }
  }
}
// #12
extension AppSchema {
  @_marker public protocol AudioEnum : AppSchema.Kind {
  }
}
// #13
extension AppSchema.Enum : AppSchema.AudioEnum {
}
// #14
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var audio: some AppSchema.AudioEnum {
    get {
        AppSchema.Enum("audio")
    }
  }
}
// #15
extension AppSchema.AudioEnum {
  @_alwaysEmitIntoClient public var appViewIdentifier: some AppSchemaEnum {
    get {
        AppSchema.Enum("AudioAppViewIdentifier")
    }
  }
  @_alwaysEmitIntoClient public var affinityState: some AppSchemaEnum {
    get {
        AppSchema.Enum("AffinityState")
    }
  }
  @_alwaysEmitIntoClient public var activity: some AppSchemaEnum {
    get {
        AppSchema.Enum("AudioActivity")
    }
  }
  @_alwaysEmitIntoClient public var invocationSource: some AppSchemaEnum {
    get {
        AppSchema.Enum("InvocationSource")
    }
  }
  @_alwaysEmitIntoClient public var playbackAttributes: some AppSchemaEnum {
    get {
        AppSchema.Enum("PlaybackAttributes")
    }
  }
  @_alwaysEmitIntoClient public var queueInsertionLocation: some AppSchemaEnum {
    get {
        AppSchema.Enum("QueueInsertionLocation")
    }
  }
}
// #16
extension AppSchema {
  @_marker public protocol BooksIntent : AppSchema.Kind {
  }
}
// #17
extension AppSchema.Intent : AppSchema.BooksIntent {
}
// #18
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var books: some AppSchema.BooksIntent {
    get {
        AppSchema.Intent("books")
    }
  }
}
// #19
extension AppSchema.BooksIntent {
  @_alwaysEmitIntoClient public var openBook: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenBookIntent")
    }
  }
  @_alwaysEmitIntoClient public var search: some AppSchemaIntent {
    get {
        AppSchema.Intent("SearchLibraryIntent")
    }
  }
  @_alwaysEmitIntoClient public var playAudiobook: some AppSchemaIntent {
    get {
        AppSchema.Intent("PlayAudiobookIntent")
    }
  }
  @_alwaysEmitIntoClient public var navigatePage: some AppSchemaIntent {
    get {
        AppSchema.Intent("NavigateBookPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateFontSize: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateBookFontSizeIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateLineSpacing: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateBookLineSpacingIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateCharacterSpacing: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateCharacterSpacingIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateWordSpacing: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateWordSpacingIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateSettings: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateBookSettingsIntent")
    }
  }
}
// #20
extension AppSchema {
  @_marker public protocol BooksEntity : AppSchema.Kind {
  }
}
// #21
extension AppSchema.Entity : AppSchema.BooksEntity {
}
// #22
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var books: some AppSchema.BooksEntity {
    get {
        AppSchema.Entity("books")
    }
  }
}
// #23
extension AppSchema.BooksEntity {
  @_alwaysEmitIntoClient public var book: some AppSchemaEntity {
    get {
        AppSchema.Entity("BookEntity")
    }
  }
  @_alwaysEmitIntoClient public var audiobook: some AppSchemaEntity {
    get {
        AppSchema.Entity("AudiobookEntity")
    }
  }
  @_alwaysEmitIntoClient public var settings: some AppSchemaEntity {
    get {
        AppSchema.Entity("BookSettingsEntity")
    }
  }
}
// #24
extension AppSchema {
  @_marker public protocol BooksEnum : AppSchema.Kind {
  }
}
// #25
extension AppSchema.Enum : AppSchema.BooksEnum {
}
// #26
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var books: some AppSchema.BooksEnum {
    get {
        AppSchema.Enum("books")
    }
  }
}
// #27
extension AppSchema.BooksEnum {
  @_alwaysEmitIntoClient public var contentType: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookContentType")
    }
  }
  @_alwaysEmitIntoClient public var font: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookFont")
    }
  }
  @_alwaysEmitIntoClient public var fontSize: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookFontSize")
    }
  }
  @_alwaysEmitIntoClient public var navigationDirection: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookNavigationDirection")
    }
  }
  @_alwaysEmitIntoClient public var relativeFontChange: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookRelativeFontChange")
    }
  }
  @_alwaysEmitIntoClient public var relativeCharacterSpacingChange: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookRelativeCharacterSpacingChange")
    }
  }
  @_alwaysEmitIntoClient public var relativeLineSpacingChange: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookRelativeLineSpacingChange")
    }
  }
  @_alwaysEmitIntoClient public var relativeWordSpacingChange: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookRelativeWordSpacingChange")
    }
  }
  @_alwaysEmitIntoClient public var theme: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookTheme")
    }
  }
  @_alwaysEmitIntoClient public var pageNavigationSetting: some AppSchemaEnum {
    get {
        AppSchema.Enum("BookPageNavigationSetting")
    }
  }
}
// #28
extension AppSchema {
  @_marker public protocol BrowserIntent : AppSchema.Kind {
  }
}
// #29
extension AppSchema.Intent : AppSchema.BrowserIntent {
}
// #30
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var browser: some AppSchema.BrowserIntent {
    get {
        AppSchema.Intent("browser")
    }
  }
}
// #31
extension AppSchema.BrowserIntent {
  @_alwaysEmitIntoClient public var search: some AppSchemaIntent {
    get {
        AppSchema.Intent("SearchWebIntent")
    }
  }
  @_alwaysEmitIntoClient public var createTab: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateTabIntent")
    }
  }
  @_alwaysEmitIntoClient public var switchTab: some AppSchemaIntent {
    get {
        AppSchema.Intent("SwitchToTabIntent")
    }
  }
  @_alwaysEmitIntoClient public var closeTabs: some AppSchemaIntent {
    get {
        AppSchema.Intent("CloseTabsIntent")
    }
  }
  @_alwaysEmitIntoClient public var createWindow: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateWindowIntent")
    }
  }
  @_alwaysEmitIntoClient public var closeWindows: some AppSchemaIntent {
    get {
        AppSchema.Intent("CloseWindowsIntent")
    }
  }
  @_alwaysEmitIntoClient public var bookmarkTab: some AppSchemaIntent {
    get {
        AppSchema.Intent("BookmarkTabIntent")
    }
  }
  @_alwaysEmitIntoClient public var bookmarkURL: some AppSchemaIntent {
    get {
        AppSchema.Intent("BookmarkURLIntent")
    }
  }
  @_alwaysEmitIntoClient public var openBookmark: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenBookmarkIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteBookmarks: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteBookmarksIntent")
    }
  }
  @_alwaysEmitIntoClient public var findOnPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("FindOnPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var openURLInTab: some AppSchemaIntent {
    get {
        AppSchema.Intent("LoadURLInTabIntent")
    }
  }
  @_alwaysEmitIntoClient public var clearHistory: some AppSchemaIntent {
    get {
        AppSchema.Intent("ClearHistoryIntent")
    }
  }
}
// #32
extension AppSchema {
  @_marker public protocol BrowserEntity : AppSchema.Kind {
  }
}
// #33
extension AppSchema.Entity : AppSchema.BrowserEntity {
}
// #34
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var browser: some AppSchema.BrowserEntity {
    get {
        AppSchema.Entity("browser")
    }
  }
}
// #35
extension AppSchema.BrowserEntity {
  @_alwaysEmitIntoClient public var tab: some AppSchemaEntity {
    get {
        AppSchema.Entity("TabEntity")
    }
  }
  @_alwaysEmitIntoClient public var bookmark: some AppSchemaEntity {
    get {
        AppSchema.Entity("BookmarkEntity")
    }
  }
  @_alwaysEmitIntoClient public var window: some AppSchemaEntity {
    get {
        AppSchema.Entity("WindowEntity")
    }
  }
}
// #36
extension AppSchema.BrowserEntity {
  @_alwaysEmitIntoClient public var tabGroup: some AppSchemaEntity {
    get {
        AppSchema.Entity("TabGroupEntity")
    }
  }
  @_alwaysEmitIntoClient public var readingListItem: some AppSchemaEntity {
    get {
        AppSchema.Entity("ReadingListItemEntity")
    }
  }
}
// #37
extension AppSchema {
  @_marker public protocol BrowserEnum : AppSchema.Kind {
  }
}
// #38
extension AppSchema.Enum : AppSchema.BrowserEnum {
}
// #39
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var browser: some AppSchema.BrowserEnum {
    get {
        AppSchema.Enum("browser")
    }
  }
}
// #40
extension AppSchema.BrowserEnum {
  @_alwaysEmitIntoClient public var clearHistoryTimeFrame: some AppSchemaEnum {
    get {
        AppSchema.Enum("ClearHistoryTimeFrameEnum")
    }
  }
}
// #41
extension AppSchema {
  @_marker public protocol CalendarIntent : AppSchema.Kind {
  }
}
// #42
extension AppSchema.Intent : AppSchema.CalendarIntent {
}
// #43
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var calendar: some AppSchema.CalendarIntent {
    get {
        AppSchema.Intent("calendar")
    }
  }
}
// #44
extension AppSchema.CalendarIntent {
  @_alwaysEmitIntoClient public var createEvent: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateEventIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteEvent: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteEventIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateEvent: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateEventIntent")
    }
  }
}
// #45
extension AppSchema {
  @_marker public protocol CalendarEntity : AppSchema.Kind {
  }
}
// #46
extension AppSchema.Entity : AppSchema.CalendarEntity {
}
// #47
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var calendar: some AppSchema.CalendarEntity {
    get {
        AppSchema.Entity("calendar")
    }
  }
}
// #48
extension AppSchema.CalendarEntity {
  @_alwaysEmitIntoClient public var attendee: some AppSchemaEntity {
    get {
        AppSchema.Entity("AttendeeEntity")
    }
  }
  @_alwaysEmitIntoClient public var calendar: some AppSchemaEntity {
    get {
        AppSchema.Entity("CalendarEntity")
    }
  }
  @_alwaysEmitIntoClient public var event: some AppSchemaEntity {
    get {
        AppSchema.Entity("EventEntity")
    }
  }
}
// #49
extension AppSchema {
  @_marker public protocol CalendarEnum : AppSchema.Kind {
  }
}
// #50
extension AppSchema.Enum : AppSchema.CalendarEnum {
}
// #51
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var calendar: some AppSchema.CalendarEnum {
    get {
        AppSchema.Enum("calendar")
    }
  }
}
// #52
extension AppSchema.CalendarEnum {
  @_alwaysEmitIntoClient public var attendeeType: some AppSchemaEnum {
    get {
        AppSchema.Enum("AttendeeType")
    }
  }
  @_alwaysEmitIntoClient public var eventStatus: some AppSchemaEnum {
    get {
        AppSchema.Enum("EventEntityStatus")
    }
  }
  @_alwaysEmitIntoClient public var eventSpan: some AppSchemaEnum {
    get {
        AppSchema.Enum("EventSpan")
    }
  }
  @_alwaysEmitIntoClient public var attendeeStatus: some AppSchemaEnum {
    get {
        AppSchema.Enum("ParticipantStatus")
    }
  }
}
// #53
extension AppSchema {
  @_marker public protocol CameraIntent : AppSchema.Kind {
  }
}
// #54
extension AppSchema.Intent : AppSchema.CameraIntent {
}
// #55
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var camera: some AppSchema.CameraIntent {
    get {
        AppSchema.Intent("camera")
    }
  }
}
// #56
extension AppSchema.CameraIntent {
  @_alwaysEmitIntoClient public var switchDevice: some AppSchemaIntent {
    get {
        AppSchema.Intent("FlipCameraIntent")
    }
  }
  @_alwaysEmitIntoClient public var startCapture: some AppSchemaIntent {
    get {
        AppSchema.Intent("StartCameraCaptureIntent")
    }
  }
  @_alwaysEmitIntoClient public var openInCaptureMode: some AppSchemaIntent {
    get {
        AppSchema.Intent("NavigateToCaptureModeIntent")
    }
  }
  @_alwaysEmitIntoClient public var setDevice: some AppSchemaIntent {
    get {
        AppSchema.Intent("SetActiveDeviceIntent")
    }
  }
  @_alwaysEmitIntoClient public var stopCapture: some AppSchemaIntent {
    get {
        AppSchema.Intent("StopCaptureIntent")
    }
  }
}
// #57
extension AppSchema {
  @_marker public protocol CameraEnum : AppSchema.Kind {
  }
}
// #58
extension AppSchema.Enum : AppSchema.CameraEnum {
}
// #59
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var camera: some AppSchema.CameraEnum {
    get {
        AppSchema.Enum("camera")
    }
  }
}
// #60
extension AppSchema.CameraEnum {
  @_alwaysEmitIntoClient public var captureMode: some AppSchemaEnum {
    get {
        AppSchema.Enum("CaptureMode")
    }
  }
  @_alwaysEmitIntoClient public var captureDevice: some AppSchemaEnum {
    get {
        AppSchema.Enum("CaptureDevice")
    }
  }
  @_alwaysEmitIntoClient public var captureDuration: some AppSchemaEnum {
    get {
        AppSchema.Enum("CaptureDuration")
    }
  }
}
// #61
extension AppSchema {
  @_marker public protocol ClockIntent : AppSchema.Kind {
  }
}
// #62
extension AppSchema.Intent : AppSchema.ClockIntent {
}
// #63
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var clock: some AppSchema.ClockIntent {
    get {
        AppSchema.Intent("clock")
    }
  }
}
// #64
extension AppSchema.ClockIntent {
  @_alwaysEmitIntoClient public var cancelTimer: some AppSchemaIntent {
    get {
        AppSchema.Intent("CancelTimerIntent")
    }
  }
  @_alwaysEmitIntoClient public var createAlarm: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateAlarmIntent")
    }
  }
  @_alwaysEmitIntoClient public var createTimer: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateTimerIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteAlarm: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteAlarmIntent")
    }
  }
  @_alwaysEmitIntoClient public var dismissAlarm: some AppSchemaIntent {
    get {
        AppSchema.Intent("DismissAlarmIntent")
    }
  }
  @_alwaysEmitIntoClient public var lapStopwatch: some AppSchemaIntent {
    get {
        AppSchema.Intent("LapStopwatchIntent")
    }
  }
  @_alwaysEmitIntoClient public var pauseTimer: some AppSchemaIntent {
    get {
        AppSchema.Intent("PauseTimerIntent")
    }
  }
  @_alwaysEmitIntoClient public var resumeTimer: some AppSchemaIntent {
    get {
        AppSchema.Intent("ResumeTimerIntent")
    }
  }
  @_alwaysEmitIntoClient public var snoozeAlarm: some AppSchemaIntent {
    get {
        AppSchema.Intent("SnoozeAlarmIntent")
    }
  }
  @_alwaysEmitIntoClient public var startStopwatch: some AppSchemaIntent {
    get {
        AppSchema.Intent("StartStopwatchIntent")
    }
  }
  @_alwaysEmitIntoClient public var stopStopwatch: some AppSchemaIntent {
    get {
        AppSchema.Intent("StopStopwatchIntent")
    }
  }
  @_alwaysEmitIntoClient public var resetStopwatch: some AppSchemaIntent {
    get {
        AppSchema.Intent("ResetStopwatchIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateAlarm: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateAlarmIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateTimer: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateTimerIntent")
    }
  }
}
// #65
extension AppSchema {
  @_marker public protocol ClockEntity : AppSchema.Kind {
  }
}
// #66
extension AppSchema.Entity : AppSchema.ClockEntity {
}
// #67
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var clock: some AppSchema.ClockEntity {
    get {
        AppSchema.Entity("clock")
    }
  }
}
// #68
extension AppSchema.ClockEntity {
  @_alwaysEmitIntoClient public var alarm: some AppSchemaEntity {
    get {
        AppSchema.Entity("AlarmEntity")
    }
  }
  @_alwaysEmitIntoClient public var stopwatch: some AppSchemaEntity {
    get {
        AppSchema.Entity("StopwatchEntity")
    }
  }
  @_alwaysEmitIntoClient public var timer: some AppSchemaEntity {
    get {
        AppSchema.Entity("TimerEntity")
    }
  }
}
// #69
extension AppSchema {
  @_marker public protocol ClockEnum : AppSchema.Kind {
  }
}
// #70
extension AppSchema.Enum : AppSchema.ClockEnum {
}
// #71
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var clock: some AppSchema.ClockEnum {
    get {
        AppSchema.Enum("clock")
    }
  }
}
// #72
extension AppSchema.ClockEnum {
  @_alwaysEmitIntoClient public var alarmTriggerState: some AppSchemaEnum {
    get {
        AppSchema.Enum("AlarmTriggerState")
    }
  }
  @_alwaysEmitIntoClient public var stopwatchState: some AppSchemaEnum {
    get {
        AppSchema.Enum("StopwatchState")
    }
  }
  @_alwaysEmitIntoClient public var timerState: some AppSchemaEnum {
    get {
        AppSchema.Enum("TimerState")
    }
  }
}
// #73
extension AppSchema {
  @_marker public protocol FilesIntent : AppSchema.Kind {
  }
}
// #74
extension AppSchema.Intent : AppSchema.FilesIntent {
}
// #75
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var files: some AppSchema.FilesIntent {
    get {
        AppSchema.Intent("files")
    }
  }
}
// #76
extension AppSchema.FilesIntent {
  @_alwaysEmitIntoClient public var openFile: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenFileIntent")
    }
  }
  @_alwaysEmitIntoClient public var moveFiles: some AppSchemaIntent {
    get {
        AppSchema.Intent("MoveFilesIntent")
    }
  }
  @_alwaysEmitIntoClient public var createFolder: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateFolderIntent")
    }
  }
  @_alwaysEmitIntoClient public var renameFile: some AppSchemaIntent {
    get {
        AppSchema.Intent("RenameFileIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteFiles: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteFilesIntent")
    }
  }
}
// #77
extension AppSchema {
  @_marker public protocol FilesEntity : AppSchema.Kind {
  }
}
// #78
extension AppSchema.Entity : AppSchema.FilesEntity {
}
// #79
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var files: some AppSchema.FilesEntity {
    get {
        AppSchema.Entity("files")
    }
  }
}
// #80
extension AppSchema.FilesEntity {
  @_alwaysEmitIntoClient public var file: some AppSchemaEntity {
    get {
        AppSchema.Entity("FileEntity")
    }
  }
}
// #81
extension AppSchema {
  @_marker public protocol JournalIntent : AppSchema.Kind {
  }
}
// #82
extension AppSchema.Intent : AppSchema.JournalIntent {
}
// #83
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var journal: some AppSchema.JournalIntent {
    get {
        AppSchema.Intent("journal")
    }
  }
}
// #84
extension AppSchema.JournalIntent {
  @_alwaysEmitIntoClient public var createEntry: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateJournalEntryIntent")
    }
  }
  @_alwaysEmitIntoClient public var createAudioEntry: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateJournalAudioEntryIntent")
    }
  }
  @_alwaysEmitIntoClient public var search: some AppSchemaIntent {
    get {
        AppSchema.Intent("SearchJournalEntriesIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateEntry: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateJournalEntryIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteEntry: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteJournalEntryIntent")
    }
  }
}
// #85
extension AppSchema {
  @_marker public protocol JournalEntity : AppSchema.Kind {
  }
}
// #86
extension AppSchema.Entity : AppSchema.JournalEntity {
}
// #87
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var journal: some AppSchema.JournalEntity {
    get {
        AppSchema.Entity("journal")
    }
  }
}
// #88
extension AppSchema.JournalEntity {
  @_alwaysEmitIntoClient public var entry: some AppSchemaEntity {
    get {
        AppSchema.Entity("JournalEntity")
    }
  }
}
// #89
extension AppSchema {
  @_marker public protocol MailIntent : AppSchema.Kind {
  }
}
// #90
extension AppSchema.Intent : AppSchema.MailIntent {
}
// #91
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var mail: some AppSchema.MailIntent {
    get {
        AppSchema.Intent("mail")
    }
  }
}
// #92
extension AppSchema.MailIntent {
  @_alwaysEmitIntoClient public var createDraft: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateDraftIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateDraft: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateDraftIntent")
    }
  }
  @_alwaysEmitIntoClient public var saveDraft: some AppSchemaIntent {
    get {
        AppSchema.Intent("SaveDraftIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteDraft: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteDraftIntent")
    }
  }
  @_alwaysEmitIntoClient public var sendDraft: some AppSchemaIntent {
    get {
        AppSchema.Intent("SendDraftIntent")
    }
  }
  @_alwaysEmitIntoClient public var forwardMail: some AppSchemaIntent {
    get {
        AppSchema.Intent("ForwardMailIntent")
    }
  }
  @_alwaysEmitIntoClient public var replyMail: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReplyMailIntent")
    }
  }
  @_alwaysEmitIntoClient public var archiveMail: some AppSchemaIntent {
    get {
        AppSchema.Intent("ArchiveMailIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteMail: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteMailIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateMail: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateMailIntent")
    }
  }
}
// #93
extension AppSchema.MailIntent {
  @_alwaysEmitIntoClient public var openDraft: some AppSchemaIntent {
    get {
        AppSchema.Intent("MailOpenDraft")
    }
  }
  @_alwaysEmitIntoClient public var openMessage: some AppSchemaIntent {
    get {
        AppSchema.Intent("MailOpenMessage")
    }
  }
}
// #94
extension AppSchema {
  @_marker public protocol MailEntity : AppSchema.Kind {
  }
}
// #95
extension AppSchema.Entity : AppSchema.MailEntity {
}
// #96
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var mail: some AppSchema.MailEntity {
    get {
        AppSchema.Entity("mail")
    }
  }
}
// #97
extension AppSchema.MailEntity {
  @_alwaysEmitIntoClient public var account: some AppSchemaEntity {
    get {
        AppSchema.Entity("MailAccountEntity")
    }
  }
  @_alwaysEmitIntoClient public var mailbox: some AppSchemaEntity {
    get {
        AppSchema.Entity("MailboxEntity")
    }
  }
  @_alwaysEmitIntoClient public var draft: some AppSchemaEntity {
    get {
        AppSchema.Entity("MailDraftEntity")
    }
  }
  @_alwaysEmitIntoClient public var message: some AppSchemaEntity {
    get {
        AppSchema.Entity("MailMessageEntity")
    }
  }
}
// #98
extension AppSchema.MailEntity {
  @_alwaysEmitIntoClient public var thread: some AppSchemaEntity {
    get {
        AppSchema.Entity("MailThreadEntity")
    }
  }
}
// #99
extension AppSchema {
  @_marker public protocol MailEnum : AppSchema.Kind {
  }
}
// #100
extension AppSchema.Enum : AppSchema.MailEnum {
}
// #101
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var mail: some AppSchema.MailEnum {
    get {
        AppSchema.Enum("mail")
    }
  }
}
// #102
extension AppSchema.MailEnum {
  @_alwaysEmitIntoClient public var category: some AppSchemaEnum {
    get {
        AppSchema.Enum("MailCategory")
    }
  }
}
// #103
extension AppSchema {
  @_marker public protocol MapsIntent : AppSchema.Kind {
  }
}
// #104
extension AppSchema.Intent : AppSchema.MapsIntent {
}
// #105
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var maps: some AppSchema.MapsIntent {
    get {
        AppSchema.Intent("maps")
    }
  }
}
// #106
extension AppSchema.MapsIntent {
  @_alwaysEmitIntoClient public var shareETA: some AppSchemaIntent {
    get {
        AppSchema.Intent("MapsShareETAIntent")
    }
  }
  @_alwaysEmitIntoClient public var startNavigation: some AppSchemaIntent {
    get {
        AppSchema.Intent("MapsStartNavigationIntent")
    }
  }
  @_alwaysEmitIntoClient public var stopShareETA: some AppSchemaIntent {
    get {
        AppSchema.Intent("MapsStopShareETAIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateNavigationWaypoints: some AppSchemaIntent {
    get {
        AppSchema.Intent("MapsUpdateNavigationWaypointsIntent")
    }
  }
  @_alwaysEmitIntoClient public var reportIncident: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReportIncidentIntent")
    }
  }
  @_alwaysEmitIntoClient public var stopNavigation: some AppSchemaIntent {
    get {
        AppSchema.Intent("StopNavigationIntent")
    }
  }
}
// #107
extension AppSchema {
  @_marker public protocol MapsEntity : AppSchema.Kind {
  }
}
// #108
extension AppSchema.Entity : AppSchema.MapsEntity {
}
// #109
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var maps: some AppSchema.MapsEntity {
    get {
        AppSchema.Entity("maps")
    }
  }
}
// #110
extension AppSchema.MapsEntity {
  @_alwaysEmitIntoClient public var currentLocation: some AppSchemaEntity {
    get {
        AppSchema.Entity("MapsCurrentLocationEntity")
    }
  }
  @_alwaysEmitIntoClient public var navigationSession: some AppSchemaEntity {
    get {
        AppSchema.Entity("MapsNavigationSessionEntity")
    }
  }
  @_alwaysEmitIntoClient public var place: some AppSchemaEntity {
    get {
        AppSchema.Entity("MapsPlaceEntity")
    }
  }
  @_alwaysEmitIntoClient public var operatingHours: some AppSchemaEntity {
    get {
        AppSchema.Entity("MapsOperatingHoursEntity")
    }
  }
  @_alwaysEmitIntoClient public var operatingTimeRange: some AppSchemaEntity {
    get {
        AppSchema.Entity("MapsOperatingTimeRangeEntity")
    }
  }
  @_alwaysEmitIntoClient public var rating: some AppSchemaEntity {
    get {
        AppSchema.Entity("MapsRating")
    }
  }
}
// #111
extension AppSchema {
  @_marker public protocol MapsEnum : AppSchema.Kind {
  }
}
// #112
extension AppSchema.Enum : AppSchema.MapsEnum {
}
// #113
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var maps: some AppSchema.MapsEnum {
    get {
        AppSchema.Enum("maps")
    }
  }
}
// #114
extension AppSchema.MapsEnum {
  @_alwaysEmitIntoClient public var incident: some AppSchemaEnum {
    get {
        AppSchema.Enum("MapsIncidentEnum")
    }
  }
  @_alwaysEmitIntoClient public var navigationPreferences: some AppSchemaEnum {
    get {
        AppSchema.Enum("MapsNavigationPreferencesEnum")
    }
  }
  @_alwaysEmitIntoClient public var operatingStatus: some AppSchemaEnum {
    get {
        AppSchema.Enum("MapsOperatingStatusEnum")
    }
  }
  @_alwaysEmitIntoClient public var priceRange: some AppSchemaEnum {
    get {
        AppSchema.Enum("MapsPriceRangeEnum")
    }
  }
  @_alwaysEmitIntoClient public var transportType: some AppSchemaEnum {
    get {
        AppSchema.Enum("MapsTransportTypeEnum")
    }
  }
  @_alwaysEmitIntoClient public var ratingDescriptor: some AppSchemaEnum {
    get {
        AppSchema.Enum("MapsRatingDescriptor")
    }
  }
  @_alwaysEmitIntoClient public var amenity: some AppSchemaEnum {
    get {
        AppSchema.Enum("MapsAmenityTypeEnum")
    }
  }
}
// #115
extension AppSchema {
  @_marker public protocol MessagesIntent : AppSchema.Kind {
  }
}
// #116
extension AppSchema.Intent : AppSchema.MessagesIntent {
}
// #117
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var messages: some AppSchema.MessagesIntent {
    get {
        AppSchema.Intent("messages")
    }
  }
}
// #118
extension AppSchema.MessagesIntent {
  @_alwaysEmitIntoClient public var editSentMessage: some AppSchemaIntent {
    get {
        AppSchema.Intent("EditSentMessageIntent")
    }
  }
  @_alwaysEmitIntoClient public var sendMessage: some AppSchemaIntent {
    get {
        AppSchema.Intent("SendMessageIntent")
    }
  }
  @_alwaysEmitIntoClient public var setMessageReadStatus: some AppSchemaIntent {
    get {
        AppSchema.Intent("SetMessageReadStatusIntent")
    }
  }
  @_alwaysEmitIntoClient public var draftMessage: some AppSchemaIntent {
    get {
        AppSchema.Intent("DraftMessageIntent")
    }
  }
  @_alwaysEmitIntoClient public var unsendMessage: some AppSchemaIntent {
    get {
        AppSchema.Intent("UnsendMessageIntent")
    }
  }
}
// #119
extension AppSchema {
  @_marker public protocol MessagesEntity : AppSchema.Kind {
  }
}
// #120
extension AppSchema.Entity : AppSchema.MessagesEntity {
}
// #121
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var messages: some AppSchema.MessagesEntity {
    get {
        AppSchema.Entity("messages")
    }
  }
}
// #122
extension AppSchema.MessagesEntity {
  @_alwaysEmitIntoClient public var conversation: some AppSchemaEntity {
    get {
        AppSchema.Entity("ConversationEntity")
    }
  }
  @_alwaysEmitIntoClient public var customAttachment: some AppSchemaEntity {
    get {
        AppSchema.Entity("CustomAttachment")
    }
  }
  @_alwaysEmitIntoClient public var message: some AppSchemaEntity {
    get {
        AppSchema.Entity("MessageEntity")
    }
  }
  @_alwaysEmitIntoClient public var messagePerson: some AppSchemaEntity {
    get {
        AppSchema.Entity("MessagePerson")
    }
  }
}
// #123
extension AppSchema {
  @_marker public protocol MessagesEnum : AppSchema.Kind {
  }
}
// #124
extension AppSchema.Enum : AppSchema.MessagesEnum {
}
// #125
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var messages: some AppSchema.MessagesEnum {
    get {
        AppSchema.Enum("messages")
    }
  }
}
// #126
extension AppSchema.MessagesEnum {
  @_alwaysEmitIntoClient public var conversationAttribute: some AppSchemaEnum {
    get {
        AppSchema.Enum("ConversationAttribute")
    }
  }
  @_alwaysEmitIntoClient public var messageAttribute: some AppSchemaEnum {
    get {
        AppSchema.Enum("MessageAttribute")
    }
  }
  @_alwaysEmitIntoClient public var messageEffect: some AppSchemaEnum {
    get {
        AppSchema.Enum("MessageEffect")
    }
  }
  @_alwaysEmitIntoClient public var messageType: some AppSchemaEnum {
    get {
        AppSchema.Enum("MessageType")
    }
  }
  @_alwaysEmitIntoClient public var customReaction: some AppSchemaEnum {
    get {
        AppSchema.Enum("CustomReaction")
    }
  }
}
// #127
extension AppSchema {
  @_marker public protocol NotesIntent : AppSchema.Kind {
  }
}
// #128
extension AppSchema.Intent : AppSchema.NotesIntent {
}
// #129
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var notes: some AppSchema.NotesIntent {
    get {
        AppSchema.Intent("notes")
    }
  }
}
// #130
extension AppSchema.NotesIntent {
  @_alwaysEmitIntoClient public var createNote: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateNoteIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateNote: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateNoteIntent")
    }
  }
  @_alwaysEmitIntoClient public var appendText: some AppSchemaIntent {
    get {
        AppSchema.Intent("NoteAppendTextIntent")
    }
  }
}
// #131
extension AppSchema {
  @_marker public protocol NotesEntity : AppSchema.Kind {
  }
}
// #132
extension AppSchema.Entity : AppSchema.NotesEntity {
}
// #133
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var notes: some AppSchema.NotesEntity {
    get {
        AppSchema.Entity("notes")
    }
  }
}
// #134
extension AppSchema.NotesEntity {
  @_alwaysEmitIntoClient public var note: some AppSchemaEntity {
    get {
        AppSchema.Entity("NoteEntity")
    }
  }
  @_alwaysEmitIntoClient public var account: some AppSchemaEntity {
    get {
        AppSchema.Entity("AccountEntity")
    }
  }
  @_alwaysEmitIntoClient public var folder: some AppSchemaEntity {
    get {
        AppSchema.Entity("FolderEntity")
    }
  }
}
// #135
extension AppSchema {
  @_marker public protocol PhoneIntent : AppSchema.Kind {
  }
}
// #136
extension AppSchema.Intent : AppSchema.PhoneIntent {
}
// #137
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var phone: some AppSchema.PhoneIntent {
    get {
        AppSchema.Intent("phone")
    }
  }
}
// #138
extension AppSchema.PhoneIntent {
  @_alwaysEmitIntoClient public var startCall: some AppSchemaIntent {
    get {
        AppSchema.Intent("StartCallIntent")
    }
  }
}
// #139
extension AppSchema {
  @_marker public protocol PhoneEntity : AppSchema.Kind {
  }
}
// #140
extension AppSchema.Entity : AppSchema.PhoneEntity {
}
// #141
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var phone: some AppSchema.PhoneEntity {
    get {
        AppSchema.Entity("phone")
    }
  }
}
// #142
extension AppSchema.PhoneEntity {
  @_alwaysEmitIntoClient public var phonePerson: some AppSchemaEntity {
    get {
        AppSchema.Entity("PhonePerson")
    }
  }
}
// #143
extension AppSchema {
  @_marker public protocol PhoneEnum : AppSchema.Kind {
  }
}
// #144
extension AppSchema.Enum : AppSchema.PhoneEnum {
}
// #145
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var phone: some AppSchema.PhoneEnum {
    get {
        AppSchema.Enum("phone")
    }
  }
}
// #146
extension AppSchema.PhoneEnum {
  @_alwaysEmitIntoClient public var audioVisualMode: some AppSchemaEnum {
    get {
        AppSchema.Enum("CallAVMode")
    }
  }
}
// #147
extension AppSchema {
  @_marker public protocol PhotosIntent : AppSchema.Kind {
  }
}
// #148
extension AppSchema.Intent : AppSchema.PhotosIntent {
}
// #149
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var photos: some AppSchema.PhotosIntent {
    get {
        AppSchema.Intent("photos")
    }
  }
}
// #150
extension AppSchema.PhotosIntent {
  @_alwaysEmitIntoClient public var createAlbum: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateMediaAlbumIntent")
    }
  }
  @_alwaysEmitIntoClient public var openAlbum: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenMediaAlbumIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateAlbum: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateMediaAlbumIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteAlbum: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteMediaAlbumIntent")
    }
  }
  @_alwaysEmitIntoClient public var createAssets: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateMediaAssetsIntent")
    }
  }
  @_alwaysEmitIntoClient public var openAsset: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenMediaAssetIntent")
    }
  }
  @_alwaysEmitIntoClient public var postToSharedAlbum: some AppSchemaIntent {
    get {
        AppSchema.Intent("PostToSharedAlbumIntent")
    }
  }
  @_alwaysEmitIntoClient public var addAssetsToAlbum: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddMediaAssetsToAlbumIntent")
    }
  }
  @_alwaysEmitIntoClient public var removeAssetsFromAlbum: some AppSchemaIntent {
    get {
        AppSchema.Intent("RemoveMediaAssetsFromAlbumIntent")
    }
  }
  @_alwaysEmitIntoClient public var search: some AppSchemaIntent {
    get {
        AppSchema.Intent("SearchMediaIntent")
    }
  }
  @_alwaysEmitIntoClient public var setWarmth: some AppSchemaIntent {
    get {
        AppSchema.Intent("SetMediaWarmthIntent")
    }
  }
  @_alwaysEmitIntoClient public var cleanupPhoto: some AppSchemaIntent {
    get {
        AppSchema.Intent("CleanupMediaIntent")
    }
  }
  @_alwaysEmitIntoClient public var toggleSuggestedEdits: some AppSchemaIntent {
    get {
        AppSchema.Intent("EnhanceMediaIntent")
    }
  }
  @_alwaysEmitIntoClient public var setFilter: some AppSchemaIntent {
    get {
        AppSchema.Intent("ApplyMediaFilterIntent")
    }
  }
  @_alwaysEmitIntoClient public var crop: some AppSchemaIntent {
    get {
        AppSchema.Intent("CropMediaIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateAsset: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateMediaAssetIntent")
    }
  }
  @_alwaysEmitIntoClient public var duplicateAssets: some AppSchemaIntent {
    get {
        AppSchema.Intent("DuplicateMediaAssetsIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteAssets: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteMediaAssetsIntent")
    }
  }
  @_alwaysEmitIntoClient public var copyEdits: some AppSchemaIntent {
    get {
        AppSchema.Intent("CopyMediaEditsIntent")
    }
  }
  @_alwaysEmitIntoClient public var pasteEdits: some AppSchemaIntent {
    get {
        AppSchema.Intent("PasteMediaEditsIntent")
    }
  }
  @_alwaysEmitIntoClient public var setDepth: some AppSchemaIntent {
    get {
        AppSchema.Intent("SetMediaApertureIntent")
    }
  }
  @_alwaysEmitIntoClient public var setExposure: some AppSchemaIntent {
    get {
        AppSchema.Intent("SetMediaExposureIntent")
    }
  }
  @_alwaysEmitIntoClient public var setSaturation: some AppSchemaIntent {
    get {
        AppSchema.Intent("SetMediaSaturationIntent")
    }
  }
  @_alwaysEmitIntoClient public var setRotation: some AppSchemaIntent {
    get {
        AppSchema.Intent("RotateMediaIntent")
    }
  }
  @_alwaysEmitIntoClient public var toggleDepth: some AppSchemaIntent {
    get {
        AppSchema.Intent("SetMediaDepthIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateRecognizedPerson: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateMediaPersonIntent")
    }
  }
  @_alwaysEmitIntoClient public var straighten: some AppSchemaIntent {
    get {
        AppSchema.Intent("StraightenMediaIntent")
    }
  }
}
// #151
extension AppSchema.PhotosIntent {
  @_alwaysEmitIntoClient public var editAsset: some AppSchemaIntent {
    get {
        AppSchema.Intent("EditAsset")
    }
  }
}
// #152
extension AppSchema {
  @_marker public protocol PhotosEntity : AppSchema.Kind {
  }
}
// #153
extension AppSchema.Entity : AppSchema.PhotosEntity {
}
// #154
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var photos: some AppSchema.PhotosEntity {
    get {
        AppSchema.Entity("photos")
    }
  }
}
// #155
extension AppSchema.PhotosEntity {
  @_alwaysEmitIntoClient public var asset: some AppSchemaEntity {
    get {
        AppSchema.Entity("PhotoEntity")
    }
  }
  @_alwaysEmitIntoClient public var album: some AppSchemaEntity {
    get {
        AppSchema.Entity("PhotoAlbumEntity")
    }
  }
  @_alwaysEmitIntoClient public var recognizedPerson: some AppSchemaEntity {
    get {
        AppSchema.Entity("PhotoPersonEntity")
    }
  }
}
// #156
extension AppSchema {
  @_marker public protocol PhotosEnum : AppSchema.Kind {
  }
}
// #157
extension AppSchema.Enum : AppSchema.PhotosEnum {
}
// #158
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var photos: some AppSchema.PhotosEnum {
    get {
        AppSchema.Enum("photos")
    }
  }
}
// #159
extension AppSchema.PhotosEnum {
  @_alwaysEmitIntoClient public var assetType: some AppSchemaEnum {
    get {
        AppSchema.Enum("PhotoAssetType")
    }
  }
  @_alwaysEmitIntoClient public var albumType: some AppSchemaEnum {
    get {
        AppSchema.Enum("PhotoAlbumType")
    }
  }
  @_alwaysEmitIntoClient public var filterType: some AppSchemaEnum {
    get {
        AppSchema.Enum("PhotoFilterEffectType")
    }
  }
  @_alwaysEmitIntoClient public var rotationDirection: some AppSchemaEnum {
    get {
        AppSchema.Enum("PhotoRotationDirection")
    }
  }
}
// #160
extension AppSchema {
  @_marker public protocol PresentationIntent : AppSchema.Kind {
  }
}
// #161
extension AppSchema.Intent : AppSchema.PresentationIntent {
}
// #162
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var presentation: some AppSchema.PresentationIntent {
    get {
        AppSchema.Intent("presentation")
    }
  }
}
// #163
extension AppSchema.PresentationIntent {
  @_alwaysEmitIntoClient public var create: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreatePresentationIntent")
    }
  }
  @_alwaysEmitIntoClient public var open: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenPresentationIntent")
    }
  }
  @_alwaysEmitIntoClient public var update: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdatePresentationIntent")
    }
  }
  @_alwaysEmitIntoClient public var startPlayback: some AppSchemaIntent {
    get {
        AppSchema.Intent("StartPlaybackPresentationIntent")
    }
  }
  @_alwaysEmitIntoClient public var stopPlayback: some AppSchemaIntent {
    get {
        AppSchema.Intent("StopPlaybackPresentationIntent")
    }
  }
  @_alwaysEmitIntoClient public var createSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreatePresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var openSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenPresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var setSlideTitle: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdatePresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var addImageToSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddImageToPresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var addVideoToSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddVideoToPresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var addAudioToSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddAudioToPresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var addTextBoxToSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddTextBoxToPresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var addCommentToSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddCommentToPresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var addWebVideoToSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddWebVideoToPresentationSlideIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteSlide: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeletePresentationSlideIntent")
    }
  }
}
// #164
extension AppSchema {
  @_marker public protocol PresentationEntity : AppSchema.Kind {
  }
}
// #165
extension AppSchema.Entity : AppSchema.PresentationEntity {
}
// #166
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var presentation: some AppSchema.PresentationEntity {
    get {
        AppSchema.Entity("presentation")
    }
  }
}
// #167
extension AppSchema.PresentationEntity {
  @_alwaysEmitIntoClient public var slide: some AppSchemaEntity {
    get {
        AppSchema.Entity("PresentationSlideEntity")
    }
  }
  @_alwaysEmitIntoClient public var template: some AppSchemaEntity {
    get {
        AppSchema.Entity("PresentationTemplateEntity")
    }
  }
  @_alwaysEmitIntoClient public var document: some AppSchemaEntity {
    get {
        AppSchema.Entity("PresentationEntity")
    }
  }
}
// #168
extension AppSchema {
  @_marker public protocol ReaderIntent : AppSchema.Kind {
  }
}
// #169
extension AppSchema.Intent : AppSchema.ReaderIntent {
}
// #170
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var reader: some AppSchema.ReaderIntent {
    get {
        AppSchema.Intent("reader")
    }
  }
}
// #171
extension AppSchema.ReaderIntent {
  @_alwaysEmitIntoClient public var rotateDocuments: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderRotateDocumentsIntent")
    }
  }
  @_alwaysEmitIntoClient public var resizeDocuments: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderResizeDocumentsIntent")
    }
  }
  @_alwaysEmitIntoClient public var openPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderOpenPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var enhanceDocuments: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderEnhanceDocumentsIntent")
    }
  }
  @_alwaysEmitIntoClient public var searchDocuments: some AppSchemaIntent {
    get {
        AppSchema.Intent("SearchReaderDocumentsIntent")
    }
  }
  @_alwaysEmitIntoClient public var openDocument: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderOpenDocumentsIntent")
    }
  }
  @_alwaysEmitIntoClient public var rotatePages: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderRotatePagesIntent")
    }
  }
  @_alwaysEmitIntoClient public var deletePages: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderDeletePagesIntent")
    }
  }
  @_alwaysEmitIntoClient public var insertPages: some AppSchemaIntent {
    get {
        AppSchema.Intent("ReaderInsertPagesIntent")
    }
  }
}
// #172
extension AppSchema {
  @_marker public protocol ReaderEntity : AppSchema.Kind {
  }
}
// #173
extension AppSchema.Entity : AppSchema.ReaderEntity {
}
// #174
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var reader: some AppSchema.ReaderEntity {
    get {
        AppSchema.Entity("reader")
    }
  }
}
// #175
extension AppSchema.ReaderEntity {
  @_alwaysEmitIntoClient public var page: some AppSchemaEntity {
    get {
        AppSchema.Entity("ReaderPageEntity")
    }
  }
  @_alwaysEmitIntoClient public var document: some AppSchemaEntity {
    get {
        AppSchema.Entity("ReaderDocumentEntity")
    }
  }
}
// #176
extension AppSchema {
  @_marker public protocol ReaderEnum : AppSchema.Kind {
  }
}
// #177
extension AppSchema.Enum : AppSchema.ReaderEnum {
}
// #178
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var reader: some AppSchema.ReaderEnum {
    get {
        AppSchema.Enum("reader")
    }
  }
}
// #179
extension AppSchema.ReaderEnum {
  @_alwaysEmitIntoClient public var documentKind: some AppSchemaEnum {
    get {
        AppSchema.Enum("ReaderDocumentKind")
    }
  }
}
// #180
extension AppSchema {
  @_marker public protocol RemindersIntent : AppSchema.Kind {
  }
}
// #181
extension AppSchema.Intent : AppSchema.RemindersIntent {
}
// #182
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var reminders: some AppSchema.RemindersIntent {
    get {
        AppSchema.Intent("reminders")
    }
  }
}
// #183
extension AppSchema.RemindersIntent {
  @_alwaysEmitIntoClient public var createList: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateListIntent")
    }
  }
  @_alwaysEmitIntoClient public var createReminder: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateReminderIntent")
    }
  }
  @_alwaysEmitIntoClient public var createSection: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateSectionIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteReminders: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteRemindersIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateReminder: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateReminderIntent")
    }
  }
}
// #184
extension AppSchema {
  @_marker public protocol RemindersEntity : AppSchema.Kind {
  }
}
// #185
extension AppSchema.Entity : AppSchema.RemindersEntity {
}
// #186
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var reminders: some AppSchema.RemindersEntity {
    get {
        AppSchema.Entity("reminders")
    }
  }
}
// #187
extension AppSchema.RemindersEntity {
  @_alwaysEmitIntoClient public var group: some AppSchemaEntity {
    get {
        AppSchema.Entity("GroupEntity")
    }
  }
  @_alwaysEmitIntoClient public var list: some AppSchemaEntity {
    get {
        AppSchema.Entity("ListEntity")
    }
  }
  @_alwaysEmitIntoClient public var reminder: some AppSchemaEntity {
    get {
        AppSchema.Entity("ReminderEntity")
    }
  }
  @_alwaysEmitIntoClient public var section: some AppSchemaEntity {
    get {
        AppSchema.Entity("SectionEntity")
    }
  }
  @_alwaysEmitIntoClient public var locationTrigger: some AppSchemaEntity {
    get {
        AppSchema.Entity("LocationTriggerEntity")
    }
  }
}
// #188
extension AppSchema {
  @_marker public protocol RemindersEnum : AppSchema.Kind {
  }
}
// #189
extension AppSchema.Enum : AppSchema.RemindersEnum {
}
// #190
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var reminders: some AppSchema.RemindersEnum {
    get {
        AppSchema.Enum("reminders")
    }
  }
}
// #191
extension AppSchema.RemindersEnum {
  @_alwaysEmitIntoClient public var listType: some AppSchemaEnum {
    get {
        AppSchema.Enum("ListType")
    }
  }
  @_alwaysEmitIntoClient public var locationTriggerEvent: some AppSchemaEnum {
    get {
        AppSchema.Enum("LocationTriggerEvent")
    }
  }
}
// #192
extension AppSchema {
  @_marker public protocol SpreadsheetIntent : AppSchema.Kind {
  }
}
// #193
extension AppSchema.Intent : AppSchema.SpreadsheetIntent {
}
// #194
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var spreadsheet: some AppSchema.SpreadsheetIntent {
    get {
        AppSchema.Intent("spreadsheet")
    }
  }
}
// #195
extension AppSchema.SpreadsheetIntent {
  @_alwaysEmitIntoClient public var create: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateSpreadsheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var open: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenSpreadsheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var update: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateSpreadsheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var delete: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteSpreadsheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var createSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var openSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var addImageToSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddImageToSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var addVideoToSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddVideoToSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var addAudioToSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddAudioToSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var addTextBoxToSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddTextboxToSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var addCommentToSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddCommentToSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var addWebVideoToSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddWebVideoToSheetIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteSheet: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteSheetIntent")
    }
  }
}
// #196
extension AppSchema {
  @_marker public protocol SpreadsheetEntity : AppSchema.Kind {
  }
}
// #197
extension AppSchema.Entity : AppSchema.SpreadsheetEntity {
}
// #198
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var spreadsheet: some AppSchema.SpreadsheetEntity {
    get {
        AppSchema.Entity("spreadsheet")
    }
  }
}
// #199
extension AppSchema.SpreadsheetEntity {
  @_alwaysEmitIntoClient public var sheet: some AppSchemaEntity {
    get {
        AppSchema.Entity("SheetEntity")
    }
  }
  @_alwaysEmitIntoClient public var document: some AppSchemaEntity {
    get {
        AppSchema.Entity("SpreadsheetEntity")
    }
  }
  @_alwaysEmitIntoClient public var template: some AppSchemaEntity {
    get {
        AppSchema.Entity("SpreadsheetTemplateEntity")
    }
  }
}
// #200
extension AppSchema {
  @_marker public protocol SystemIntent : AppSchema.Kind {
  }
}
// #201
extension AppSchema.Intent : AppSchema.SystemIntent {
}
// #202
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var system: some AppSchema.SystemIntent {
    get {
        AppSchema.Intent("system")
    }
  }
}
// #203
extension AppSchema.SystemIntent {
  @_alwaysEmitIntoClient public var search: some AppSchemaIntent {
    get {
        AppSchema.Intent("ShowInAppSearchResultsIntent")
    }
  }
}
// #204
extension AppSchema.SystemIntent {
  @_alwaysEmitIntoClient public var open: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenIntent")
    }
  }
  @_alwaysEmitIntoClient public var searchInApp: some AppSchemaIntent {
    get {
        AppSchema.Intent("SystemSearchInAppIntent")
    }
  }
}
// #205
extension AppSchema {
  @_marker public protocol VisualIntelligenceIntent : AppSchema.Kind {
  }
}
// #206
extension AppSchema.Intent : AppSchema.VisualIntelligenceIntent {
}
// #207
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var visualIntelligence: some AppSchema.VisualIntelligenceIntent {
    get {
        AppSchema.Intent("visualIntelligence")
    }
  }
}
// #208
extension AppSchema.VisualIntelligenceIntent {
  @_alwaysEmitIntoClient public var semanticContentSearch: some AppSchemaIntent {
    get {
        AppSchema.Intent("ShowVisualSearchResultsInAppIntent")
    }
  }
}
// #209
extension AppSchema {
  @_marker public protocol WhiteboardIntent : AppSchema.Kind {
  }
}
// #210
extension AppSchema.Intent : AppSchema.WhiteboardIntent {
}
// #211
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var whiteboard: some AppSchema.WhiteboardIntent {
    get {
        AppSchema.Intent("whiteboard")
    }
  }
}
// #212
extension AppSchema.WhiteboardIntent {
  @_alwaysEmitIntoClient public var createItem: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateCanvasItemIntent")
    }
  }
  @_alwaysEmitIntoClient public var createBoard: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateCanvasBoardIntent")
    }
  }
  @_alwaysEmitIntoClient public var openBoard: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenCanvasBoardIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateBoard: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateCanvasBoardIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteBoard: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteCanvasBoardIntent")
    }
  }
  @_alwaysEmitIntoClient public var updateItem: some AppSchemaIntent {
    get {
        AppSchema.Intent("UpdateCanvasItemIntent")
    }
  }
  @_alwaysEmitIntoClient public var deleteItem: some AppSchemaIntent {
    get {
        AppSchema.Intent("DeleteCanvasItemIntent")
    }
  }
}
// #213
extension AppSchema {
  @_marker public protocol WhiteboardEntity : AppSchema.Kind {
  }
}
// #214
extension AppSchema.Entity : AppSchema.WhiteboardEntity {
}
// #215
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var whiteboard: some AppSchema.WhiteboardEntity {
    get {
        AppSchema.Entity("whiteboard")
    }
  }
}
// #216
extension AppSchema.WhiteboardEntity {
  @_alwaysEmitIntoClient public var board: some AppSchemaEntity {
    get {
        AppSchema.Entity("CanvasEntity")
    }
  }
  @_alwaysEmitIntoClient public var item: some AppSchemaEntity {
    get {
        AppSchema.Entity("CanvasItemEntity")
    }
  }
}
// #217
extension AppSchema {
  @_marker public protocol WhiteboardEnum : AppSchema.Kind {
  }
}
// #218
extension AppSchema.Enum : AppSchema.WhiteboardEnum {
}
// #219
extension AppSchemaEnum where Self == AppSchema.Enum {
  @_alwaysEmitIntoClient public static var whiteboard: some AppSchema.WhiteboardEnum {
    get {
        AppSchema.Enum("whiteboard")
    }
  }
}
// #220
extension AppSchema.WhiteboardEnum {
  @_alwaysEmitIntoClient public var itemType: some AppSchemaEnum {
    get {
        AppSchema.Enum("CanvasItemType")
    }
  }
  @_alwaysEmitIntoClient public var color: some AppSchemaEnum {
    get {
        AppSchema.Enum("CanvasColor")
    }
  }
}
// #221
extension AppSchema {
  @_marker public protocol WordProcessorIntent : AppSchema.Kind {
  }
}
// #222
extension AppSchema.Intent : AppSchema.WordProcessorIntent {
}
// #223
extension AppSchemaIntent where Self == AppSchema.Intent {
  @_alwaysEmitIntoClient public static var wordProcessor: some AppSchema.WordProcessorIntent {
    get {
        AppSchema.Intent("wordProcessor")
    }
  }
}
// #224
extension AppSchema.WordProcessorIntent {
  @_alwaysEmitIntoClient public var create: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateWordProcessorDocumentIntent")
    }
  }
  @_alwaysEmitIntoClient public var open: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenWordProcessorDocumentIntent")
    }
  }
  @_alwaysEmitIntoClient public var createPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("CreateWordProcessorPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var openPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("OpenWordProcessorPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var addTextBoxToPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddTextBoxToWordProcessorPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var addVideoToPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddVideoToWordProcessorPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var addImageToPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddImageToWordProcessorPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var addAudioToPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddAudioToWordProcessorPageIntent")
    }
  }
  @_alwaysEmitIntoClient public var addWebVideoToPage: some AppSchemaIntent {
    get {
        AppSchema.Intent("AddWebVideoToWordProcessorPageIntent")
    }
  }
}
// #225
extension AppSchema {
  @_marker public protocol WordProcessorEntity : AppSchema.Kind {
  }
}
// #226
extension AppSchema.Entity : AppSchema.WordProcessorEntity {
}
// #227
extension AppSchemaEntity where Self == AppSchema.Entity {
  @_alwaysEmitIntoClient public static var wordProcessor: some AppSchema.WordProcessorEntity {
    get {
        AppSchema.Entity("wordProcessor")
    }
  }
}
// #228
extension AppSchema.WordProcessorEntity {
  @_alwaysEmitIntoClient public var document: some AppSchemaEntity {
    get {
        AppSchema.Entity("WordProcessorDocumentEntity")
    }
  }
  @_alwaysEmitIntoClient public var template: some AppSchemaEntity {
    get {
        AppSchema.Entity("WordProcessorDocumentTemplateEntity")
    }
  }
  @_alwaysEmitIntoClient public var page: some AppSchemaEntity {
    get {
        AppSchema.Entity("WordProcessorPageEntity")
    }
  }
}
// #229
public struct AppSchema : Sendable {
  /// o identificador do esquema ("PlayVideoIntent"...) que o app adotou
  let _identificador: String
  @_marker public protocol Kind {
  }
}
// #230
@_marker public protocol AppSchemaIntent : AppSchema.Kind {
}
// #231
@_marker public protocol AppSchemaEntity : AppSchema.Kind {
}
// #232
@_marker public protocol AppSchemaEnum : AppSchema.Kind {
}
// #233
extension AppSchema {
  public struct Intent : AppSchemaIntent, AppSchema.Kind {
    let _identificador: String
    @usableFromInline
    internal init(_ identifier: String) { _identificador = identifier }
  }
  public struct Entity : AppSchemaEntity, AppSchema.Kind {
    let _identificador: String
    @usableFromInline
    internal init(_ identifier: String) { _identificador = identifier }
  }
  public struct Enum : AppSchemaEnum, AppSchema.Kind {
    let _identificador: String
    @usableFromInline
    internal init(_ identifier: String) { _identificador = identifier }
  }
  public init(_ schema: some AppSchemaIntent) { _identificador = _mosIdentificadorDoEsquema(schema) }
  public init(_ schema: some AppSchemaEntity) { _identificador = _mosIdentificadorDoEsquema(schema) }
  public init(_ schema: some AppSchemaEnum) { _identificador = _mosIdentificadorDoEsquema(schema) }
}
// #234
extension AssistantSchemas {
  @_marker public protocol AssistantIntent : AssistantSchemas.Model {
  }
}
// #235
extension AssistantSchema.IntentSchema : AssistantSchemas.AssistantIntent {
}
// #236
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var assistant: some AssistantSchemas.AssistantIntent {
    get {
        if #available(iOS 26.2, macOS 26.2, tvOS 26.2, watchOS 26.2, visionOS 26.2, *) {
            return AssistantSchema.IntentSchema("assistant")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #237
extension AssistantSchemas.AssistantIntent {
  @_alwaysEmitIntoClient public var activate: some AssistantSchemas.Intent {
    get {
        if #available(iOS 26.2, macOS 26.2, tvOS 26.2, watchOS 26.2, visionOS 26.2, *) {
            return AssistantSchema.IntentSchema("ActivateAssistantIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #238
extension AssistantSchemas {
  @_marker public protocol BooksIntent : AssistantSchemas.Model {
  }
}
// #239
extension AssistantSchemas.IntentSchema : AssistantSchemas.BooksIntent {
}
// #240
extension AssistantSchema.IntentSchema : AssistantSchemas.BooksIntent {
}
// #241
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var books: some AssistantSchemas.BooksIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("books")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #242
extension AssistantSchemas.BooksIntent {
  @_alwaysEmitIntoClient public var openBook: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenBookIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var playAudiobook: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("PlayAudiobookIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var navigatePage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("NavigateBookPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateFontSize: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateBookFontSizeIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateLineSpacing: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateBookLineSpacingIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateCharacterSpacing: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateCharacterSpacingIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateWordSpacing: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateWordSpacingIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateSettings: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateBookSettingsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var search: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SearchLibraryIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #243
extension AssistantSchemas {
  @_marker public protocol BooksEntity : AssistantSchemas.Model {
  }
}
// #244
extension AssistantSchemas.EntitySchema : AssistantSchemas.BooksEntity {
}
// #245
extension AssistantSchema.EntitySchema : AssistantSchemas.BooksEntity {
}
// #246
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var books: some AssistantSchemas.BooksEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("books")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #247
extension AssistantSchemas.BooksEntity {
  @_alwaysEmitIntoClient public var book: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("BookEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var audiobook: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("AudiobookEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var settings: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("BookSettingsEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #248
extension AssistantSchemas {
  @_marker public protocol BooksEnum : AssistantSchemas.Model {
  }
}
// #249
extension AssistantSchemas.EnumSchema : AssistantSchemas.BooksEnum {
}
// #250
extension AssistantSchema.EnumSchema : AssistantSchemas.BooksEnum {
}
// #251
extension AssistantSchemas.Enum where Self == AssistantSchemas.EnumSchema {
  @_alwaysEmitIntoClient public static var books: some AssistantSchemas.BooksEnum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("books")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #252
extension AssistantSchemas.BooksEnum {
  @_alwaysEmitIntoClient public var contentType: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookContentType")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var font: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookFont")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var fontSize: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookFontSize")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var navigationDirection: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookNavigationDirection")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var relativeFontChange: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookRelativeFontChange")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var relativeCharacterSpacingChange: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookRelativeCharacterSpacingChange")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var relativeLineSpacingChange: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookRelativeLineSpacingChange")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var relativeWordSpacingChange: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookRelativeWordSpacingChange")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var theme: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookTheme")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var pageNavigationSetting: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("BookPageNavigationSetting")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #253
extension AssistantSchemas {
  @_marker public protocol BrowserIntent : AssistantSchemas.Model {
  }
}
// #254
extension AssistantSchemas.IntentSchema : AssistantSchemas.BrowserIntent {
}
// #255
extension AssistantSchema.IntentSchema : AssistantSchemas.BrowserIntent {
}
// #256
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  public static var browser: some AssistantSchemas.BrowserIntent { AssistantSchemas.IntentSchema("browser") }
}
// #257
extension AssistantSchemas.BrowserIntent {
  @_alwaysEmitIntoClient public var bookmarkTab: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("BookmarkTabIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var bookmarkURL: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("BookmarkURLIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openBookmark: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenBookmarkIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteBookmarks: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteBookmarksIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var clearHistory: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ClearHistoryIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var closeTabs: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CloseTabsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createTab: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateTabIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openURLInTab: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("LoadURLInTabIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var switchTab: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SwitchToTabIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createWindow: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateWindowIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var closeWindows: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CloseWindowsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var findOnPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("FindOnPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var search: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SearchWebIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #258
extension AssistantSchemas {
  @_marker public protocol BrowserEntity : AssistantSchemas.Model {
  }
}
// #259
extension AssistantSchemas.EntitySchema : AssistantSchemas.BrowserEntity {
}
// #260
extension AssistantSchema.EntitySchema : AssistantSchemas.BrowserEntity {
}
// #261
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var browser: some AssistantSchemas.BrowserEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("browser")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #262
extension AssistantSchemas.BrowserEntity {
  @_alwaysEmitIntoClient public var bookmark: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("BookmarkEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var tab: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("TabEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var window: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("WindowEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #263
extension AssistantSchemas {
  @_marker public protocol BrowserEnum : AssistantSchemas.Model {
  }
}
// #264
extension AssistantSchemas.EnumSchema : AssistantSchemas.BrowserEnum {
}
// #265
extension AssistantSchema.EnumSchema : AssistantSchemas.BrowserEnum {
}
// #266
extension AssistantSchemas.Enum where Self == AssistantSchemas.EnumSchema {
  @_alwaysEmitIntoClient public static var browser: some AssistantSchemas.BrowserEnum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("browser")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #267
extension AssistantSchemas.BrowserEnum {
  @_alwaysEmitIntoClient public var clearHistoryTimeFrame: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("ClearHistoryTimeFrameEnum")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #268
extension AssistantSchemas {
  @_marker public protocol CameraIntent : AssistantSchemas.Model {
  }
}
// #269
extension AssistantSchemas.IntentSchema : AssistantSchemas.CameraIntent {
}
// #270
extension AssistantSchema.IntentSchema : AssistantSchemas.CameraIntent {
}
// #271
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var camera: some AssistantSchemas.CameraIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("camera")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #272
extension AssistantSchemas.CameraIntent {
  @_alwaysEmitIntoClient public var openInCaptureMode: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("NavigateToCaptureModeIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var switchDevice: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("FlipCameraIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setDevice: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SetActiveDeviceIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var startCapture: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("StartCameraCaptureIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var stopCapture: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("StopCaptureIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #273
extension AssistantSchemas {
  @_marker public protocol CameraEnum : AssistantSchemas.Model {
  }
}
// #274
extension AssistantSchemas.EnumSchema : AssistantSchemas.CameraEnum {
}
// #275
extension AssistantSchema.EnumSchema : AssistantSchemas.CameraEnum {
}
// #276
extension AssistantSchemas.Enum where Self == AssistantSchemas.EnumSchema {
  @_alwaysEmitIntoClient public static var camera: some AssistantSchemas.CameraEnum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("camera")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #277
extension AssistantSchemas.CameraEnum {
  @_alwaysEmitIntoClient public var captureMode: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("CaptureMode")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var captureDuration: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("CaptureDuration")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var captureDevice: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("CaptureDevice")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #278
extension AssistantSchemas {
  @_marker public protocol FilesIntent : AssistantSchemas.Model {
  }
}
// #279
extension AssistantSchemas.IntentSchema : AssistantSchemas.FilesIntent {
}
// #280
extension AssistantSchema.IntentSchema : AssistantSchemas.FilesIntent {
}
// #281
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var files: some AssistantSchemas.FilesIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("files")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #282
extension AssistantSchemas.FilesIntent {
  @_alwaysEmitIntoClient public var createFolder: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateFolderIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openFile: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenFileIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteFiles: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteFilesIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var renameFile: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("RenameFileIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var moveFiles: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("MoveFilesIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #283
extension AssistantSchemas {
  @_marker public protocol FilesEntity : AssistantSchemas.Model {
  }
}
// #284
extension AssistantSchemas.EntitySchema : AssistantSchemas.FilesEntity {
}
// #285
extension AssistantSchema.EntitySchema : AssistantSchemas.FilesEntity {
}
// #286
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var files: some AssistantSchemas.FilesEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("files")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #287
extension AssistantSchemas.FilesEntity {
  @_alwaysEmitIntoClient public var file: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("FileEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #288
extension AssistantSchemas {
  @_marker public protocol JournalIntent : AssistantSchemas.Model {
  }
}
// #289
extension AssistantSchemas.IntentSchema : AssistantSchemas.JournalIntent {
}
// #290
extension AssistantSchema.IntentSchema : AssistantSchemas.JournalIntent {
}
// #291
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var journal: some AssistantSchemas.JournalIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("journal")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #292
extension AssistantSchemas.JournalIntent {
  @_alwaysEmitIntoClient public var createEntry: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateJournalEntryIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createAudioEntry: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateJournalAudioEntryIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var search: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SearchJournalEntriesIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateEntry: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateJournalEntryIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteEntry: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteJournalEntryIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #293
extension AssistantSchemas {
  @_marker public protocol JournalEntity : AssistantSchemas.Model {
  }
}
// #294
extension AssistantSchemas.EntitySchema : AssistantSchemas.JournalEntity {
}
// #295
extension AssistantSchema.EntitySchema : AssistantSchemas.JournalEntity {
}
// #296
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var journal: some AssistantSchemas.JournalEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("journal")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #297
extension AssistantSchemas.JournalEntity {
  @_alwaysEmitIntoClient public var entry: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("JournalEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #298
extension AssistantSchemas {
  @_marker public protocol MailIntent : AssistantSchemas.Model {
  }
}
// #299
extension AssistantSchemas.IntentSchema : AssistantSchemas.MailIntent {
}
// #300
extension AssistantSchema.IntentSchema : AssistantSchemas.MailIntent {
}
// #301
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var mail: some AssistantSchemas.MailIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("mail")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #302
extension AssistantSchemas.MailIntent {
  @_alwaysEmitIntoClient public var createDraft: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateDraftIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateDraft: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateDraftIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var saveDraft: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SaveDraftIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteDraft: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteDraftIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var sendDraft: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SendDraftIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var forwardMail: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ForwardMailIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var replyMail: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReplyMailIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var archiveMail: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ArchiveMailIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteMail: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteMailIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateMail: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateMailIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #303
extension AssistantSchemas {
  @_marker public protocol MailEntity : AssistantSchemas.Model {
  }
}
// #304
extension AssistantSchemas.EntitySchema : AssistantSchemas.MailEntity {
}
// #305
extension AssistantSchema.EntitySchema : AssistantSchemas.MailEntity {
}
// #306
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var mail: some AssistantSchemas.MailEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("mail")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #307
extension AssistantSchemas.MailEntity {
  @_alwaysEmitIntoClient public var account: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("MailAccountEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var mailbox: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("MailboxEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var draft: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("MailDraftEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var message: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("MailMessageEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #308
extension AssistantSchemas {
  @_marker public protocol PhotosIntent : AssistantSchemas.Model {
  }
}
// #309
extension AssistantSchemas.IntentSchema : AssistantSchemas.PhotosIntent {
}
// #310
extension AssistantSchema.IntentSchema : AssistantSchemas.PhotosIntent {
}
// #311
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var photos: some AssistantSchemas.PhotosIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("photos")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #312
extension AssistantSchemas.PhotosIntent {
  @_alwaysEmitIntoClient public var createAlbum: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateMediaAlbumIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openAlbum: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenMediaAlbumIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateAlbum: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateMediaAlbumIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteAlbum: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteMediaAlbumIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createAssets: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateMediaAssetsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openAsset: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenMediaAssetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateAsset: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateMediaAssetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteAssets: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteMediaAssetsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var duplicateAssets: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DuplicateMediaAssetsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var postToSharedAlbum: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("PostToSharedAlbumIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addAssetsToAlbum: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddMediaAssetsToAlbumIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var removeAssetsFromAlbum: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("RemoveMediaAssetsFromAlbumIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var search: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SearchMediaIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateRecognizedPerson: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateMediaPersonIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var copyEdits: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CopyMediaEditsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var pasteEdits: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("PasteMediaEditsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var cleanupPhoto: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CleanupMediaIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setExposure: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SetMediaExposureIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setSaturation: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SetMediaSaturationIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setWarmth: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SetMediaWarmthIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var toggleSuggestedEdits: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("EnhanceMediaIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setFilter: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ApplyMediaFilterIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setDepth: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SetMediaApertureIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var toggleDepth: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SetMediaDepthIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var crop: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CropMediaIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var straighten: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("StraightenMediaIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setRotation: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("RotateMediaIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #313
extension AssistantSchemas {
  @_marker public protocol PhotosEntity : AssistantSchemas.Model {
  }
}
// #314
extension AssistantSchemas.EntitySchema : AssistantSchemas.PhotosEntity {
}
// #315
extension AssistantSchema.EntitySchema : AssistantSchemas.PhotosEntity {
}
// #316
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var photos: some AssistantSchemas.PhotosEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("photos")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #317
extension AssistantSchemas.PhotosEntity {
  @_alwaysEmitIntoClient public var asset: some AssistantSchemas.Entity {
    get {
         if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
             return AssistantSchema.EntitySchema("PhotoEntity")
         } else {
             fatalError("Do not reference schema types directly")
         }
     }
  }
  @_alwaysEmitIntoClient public var album: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("PhotoAlbumEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var recognizedPerson: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("PhotoPersonEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #318
extension AssistantSchemas {
  @_marker public protocol PhotosEnum : AssistantSchemas.Model {
  }
}
// #319
extension AssistantSchemas.EnumSchema : AssistantSchemas.PhotosEnum {
}
// #320
extension AssistantSchema.EnumSchema : AssistantSchemas.PhotosEnum {
}
// #321
extension AssistantSchemas.Enum where Self == AssistantSchemas.EnumSchema {
  @_alwaysEmitIntoClient public static var photos: some AssistantSchemas.PhotosEnum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("photos")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #322
extension AssistantSchemas.PhotosEnum {
  @_alwaysEmitIntoClient public var assetType: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("PhotoAssetType")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var albumType: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("PhotoAlbumType")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var filterType: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("PhotoFilterEffectType")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var rotationDirection: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("PhotoRotationDirection")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #323
extension AssistantSchemas {
  @_marker public protocol PresentationIntent : AssistantSchemas.Model {
  }
}
// #324
extension AssistantSchemas.IntentSchema : AssistantSchemas.PresentationIntent {
}
// #325
extension AssistantSchema.IntentSchema : AssistantSchemas.PresentationIntent {
}
// #326
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var presentation: some AssistantSchemas.PresentationIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("presentation")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #327
extension AssistantSchemas.PresentationIntent {
  @_alwaysEmitIntoClient public var create: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreatePresentationIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var open: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenPresentationIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var startPlayback: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("StartPlaybackPresentationIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var stopPlayback: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("StopPlaybackPresentationIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var update: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdatePresentationIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreatePresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenPresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var setSlideTitle: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdatePresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addTextBoxToSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddTextBoxToPresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addVideoToSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddVideoToPresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addImageToSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddImageToPresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addAudioToSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddAudioToPresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addWebVideoToSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddWebVideoToPresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addCommentToSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddCommentToPresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteSlide: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeletePresentationSlideIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #328
extension AssistantSchemas {
  @_marker public protocol PresentationEntity : AssistantSchemas.Model {
  }
}
// #329
extension AssistantSchemas.EntitySchema : AssistantSchemas.PresentationEntity {
}
// #330
extension AssistantSchema.EntitySchema : AssistantSchemas.PresentationEntity {
}
// #331
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var presentation: some AssistantSchemas.PresentationEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("presentation")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #332
extension AssistantSchemas.PresentationEntity {
  @_alwaysEmitIntoClient public var slide: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("PresentationSlideEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var document: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("PresentationEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var template: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("PresentationTemplateEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #333
extension AssistantSchemas {
  @_marker public protocol ReaderIntent : AssistantSchemas.Model {
  }
}
// #334
extension AssistantSchemas.IntentSchema : AssistantSchemas.ReaderIntent {
}
// #335
extension AssistantSchema.IntentSchema : AssistantSchemas.ReaderIntent {
}
// #336
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var reader: some AssistantSchemas.ReaderIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("reader")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #337
extension AssistantSchemas.ReaderIntent {
  @_alwaysEmitIntoClient public var rotateDocuments: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderRotateDocumentsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var resizeDocuments: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderResizeDocumentsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderOpenPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var enhanceDocuments: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderEnhanceDocumentsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var searchDocuments: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("SearchReaderDocumentsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openDocument: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderOpenDocumentsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var rotatePages: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderRotatePagesIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deletePages: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderDeletePagesIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var insertPages: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ReaderInsertPagesIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #338
extension AssistantSchemas {
  @_marker public protocol ReaderEntity : AssistantSchemas.Model {
  }
}
// #339
extension AssistantSchemas.EntitySchema : AssistantSchemas.ReaderEntity {
}
// #340
extension AssistantSchema.EntitySchema : AssistantSchemas.ReaderEntity {
}
// #341
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var reader: some AssistantSchemas.ReaderEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("reader")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #342
extension AssistantSchemas.ReaderEntity {
  @_alwaysEmitIntoClient public var document: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("ReaderDocumentEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var page: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("ReaderPageEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #343
extension AssistantSchemas {
  @_marker public protocol ReaderEnum : AssistantSchemas.Model {
  }
}
// #344
extension AssistantSchemas.EnumSchema : AssistantSchemas.ReaderEnum {
}
// #345
extension AssistantSchema.EnumSchema : AssistantSchemas.ReaderEnum {
}
// #346
extension AssistantSchemas.Enum where Self == AssistantSchemas.EnumSchema {
  @_alwaysEmitIntoClient public static var reader: some AssistantSchemas.ReaderEnum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("reader")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #347
extension AssistantSchemas.ReaderEnum {
  @_alwaysEmitIntoClient public var documentKind: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("ReaderDocumentKind")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #348
extension AssistantSchemas {
  @_marker public protocol SpreadsheetIntent : AssistantSchemas.Model {
  }
}
// #349
extension AssistantSchemas.IntentSchema : AssistantSchemas.SpreadsheetIntent {
}
// #350
extension AssistantSchema.IntentSchema : AssistantSchemas.SpreadsheetIntent {
}
// #351
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var spreadsheet: some AssistantSchemas.SpreadsheetIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("spreadsheet")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #352
extension AssistantSchemas.SpreadsheetIntent {
  @_alwaysEmitIntoClient public var create: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateSpreadsheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var open: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenSpreadsheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var update: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateSpreadsheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var delete: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteSpreadsheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addImageToSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddImageToSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addTextBoxToSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddTextboxToSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addVideoToSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddVideoToSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addAudioToSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddAudioToSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addWebVideoToSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddWebVideoToSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addCommentToSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddCommentToSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteSheet: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteSheetIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #353
extension AssistantSchemas {
  @_marker public protocol SpreadsheetEntity : AssistantSchemas.Model {
  }
}
// #354
extension AssistantSchemas.EntitySchema : AssistantSchemas.SpreadsheetEntity {
}
// #355
extension AssistantSchema.EntitySchema : AssistantSchemas.SpreadsheetEntity {
}
// #356
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var spreadsheet: some AssistantSchemas.SpreadsheetEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("spreadsheet")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #357
extension AssistantSchemas.SpreadsheetEntity {
  @_alwaysEmitIntoClient public var sheet: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("SheetEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var document: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("SpreadsheetEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var template: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("SpreadsheetTemplateEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #358
extension AssistantSchemas {
  @_marker public protocol SystemIntent : AssistantSchemas.Model {
  }
}
// #359
extension AssistantSchemas.IntentSchema : AssistantSchemas.SystemIntent {
}
// #360
extension AssistantSchema.IntentSchema : AssistantSchemas.SystemIntent {
}
// #361
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var system: some AssistantSchemas.SystemIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("system")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #362
extension AssistantSchemas.SystemIntent {
  @_alwaysEmitIntoClient public var search: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("ShowInAppSearchResultsIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #363
extension AssistantSchemas {
  @_marker public protocol VisualIntelligenceIntent : AssistantSchemas.Model {
  }
}
// #364
extension AssistantSchemas.IntentSchema : AssistantSchemas.VisualIntelligenceIntent {
}
// #365
extension AssistantSchema.IntentSchema : AssistantSchemas.VisualIntelligenceIntent {
}
// #366
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var visualIntelligence: some AssistantSchemas.VisualIntelligenceIntent {
    get {
        if #available(macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *) {
            return AssistantSchema.IntentSchema("visualIntelligence")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #367
extension AssistantSchemas.VisualIntelligenceIntent {
  @_alwaysEmitIntoClient public var semanticContentSearch: some AssistantSchemas.Intent {
    get {
        if #available(macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *) {
            return AssistantSchema.IntentSchema("ShowVisualSearchResultsInAppIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #368
extension AssistantSchemas {
  @_marker public protocol WhiteboardIntent : AssistantSchemas.Model {
  }
}
// #369
extension AssistantSchemas.IntentSchema : AssistantSchemas.WhiteboardIntent {
}
// #370
extension AssistantSchema.IntentSchema : AssistantSchemas.WhiteboardIntent {
}
// #371
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var whiteboard: some AssistantSchemas.WhiteboardIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("whiteboard")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #372
extension AssistantSchemas.WhiteboardIntent {
  @_alwaysEmitIntoClient public var createBoard: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateCanvasBoardIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openBoard: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenCanvasBoardIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateBoard: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateCanvasBoardIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteBoard: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteCanvasBoardIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createItem: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateCanvasItemIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var updateItem: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("UpdateCanvasItemIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var deleteItem: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("DeleteCanvasItemIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #373
extension AssistantSchemas {
  @_marker public protocol WhiteboardEntity : AssistantSchemas.Model {
  }
}
// #374
extension AssistantSchemas.EntitySchema : AssistantSchemas.WhiteboardEntity {
}
// #375
extension AssistantSchema.EntitySchema : AssistantSchemas.WhiteboardEntity {
}
// #376
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var whiteboard: some AssistantSchemas.WhiteboardEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("whiteboard")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #377
extension AssistantSchemas.WhiteboardEntity {
  @_alwaysEmitIntoClient public var board: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("CanvasEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var item: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("CanvasItemEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #378
extension AssistantSchemas {
  @_marker public protocol WhiteboardEnum : AssistantSchemas.Model {
  }
}
// #379
extension AssistantSchemas.EnumSchema : AssistantSchemas.WhiteboardEnum {
}
// #380
extension AssistantSchema.EnumSchema : AssistantSchemas.WhiteboardEnum {
}
// #381
extension AssistantSchemas.Enum where Self == AssistantSchemas.EnumSchema {
  @_alwaysEmitIntoClient public static var whiteboard: some AssistantSchemas.WhiteboardEnum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("whiteboard")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #382
extension AssistantSchemas.WhiteboardEnum {
  @_alwaysEmitIntoClient public var color: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("CanvasColor")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var itemType: some AssistantSchemas.Enum {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EnumSchema("CanvasItemType")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #383
extension AssistantSchemas {
  @_marker public protocol WordProcessorIntent : AssistantSchemas.Model {
  }
}
// #384
extension AssistantSchemas.IntentSchema : AssistantSchemas.WordProcessorIntent {
}
// #385
extension AssistantSchema.IntentSchema : AssistantSchemas.WordProcessorIntent {
}
// #386
extension AssistantSchemas.Intent where Self == AssistantSchemas.IntentSchema {
  @_alwaysEmitIntoClient public static var wordProcessor: some AssistantSchemas.WordProcessorIntent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("wordProcessor")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #387
extension AssistantSchemas.WordProcessorIntent {
  @_alwaysEmitIntoClient public var create: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateWordProcessorDocumentIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var open: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenWordProcessorDocumentIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var createPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("CreateWordProcessorPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var openPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("OpenWordProcessorPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addTextBoxToPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddTextBoxToWordProcessorPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addVideoToPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddVideoToWordProcessorPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addImageToPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddImageToWordProcessorPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addAudioToPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddAudioToWordProcessorPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var addWebVideoToPage: some AssistantSchemas.Intent {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.IntentSchema("AddWebVideoToWordProcessorPageIntent")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #388
extension AssistantSchemas {
  @_marker public protocol WordProcessorEntity : AssistantSchemas.Model {
  }
}
// #389
extension AssistantSchemas.EntitySchema : AssistantSchemas.WordProcessorEntity {
}
// #390
extension AssistantSchema.EntitySchema : AssistantSchemas.WordProcessorEntity {
}
// #391
extension AssistantSchemas.Entity where Self == AssistantSchemas.EntitySchema {
  @_alwaysEmitIntoClient public static var wordProcessor: some AssistantSchemas.WordProcessorEntity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("wordProcessor")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #392
extension AssistantSchemas.WordProcessorEntity {
  @_alwaysEmitIntoClient public var document: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("WordProcessorDocumentEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var page: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("WordProcessorPageEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
  @_alwaysEmitIntoClient public var template: some AssistantSchemas.Entity {
    get {
        if #available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *) {
            return AssistantSchema.EntitySchema("WordProcessorDocumentTemplateEntity")
        } else {
            fatalError("Do not reference schema types directly")
        }
    }
  }
}
// #393
public struct AssistantSchema : Sendable {
  /// o identificador do esquema ("PlayVideoIntent"...) que o app adotou
  let _identificador: String
}
// #394
public enum AssistantSchemas {
  @_marker public protocol Model {
  }
  @_marker public protocol Intent : AssistantSchemas.Model {
  }
  @_marker public protocol Entity : AssistantSchemas.Model {
  }
  @_marker public protocol Enum : AssistantSchemas.Model {
  }
  public struct IntentSchema : AssistantSchemas.Intent {
      let _identificador: String
      init(_ identifier: String) { _identificador = identifier }
  }
  public struct EntitySchema : AssistantSchemas.Entity {
      let _identificador: String
      init(_ identifier: String) { _identificador = identifier }
  }
  public struct EnumSchema : AssistantSchemas.Enum {
      let _identificador: String
      init(_ identifier: String) { _identificador = identifier }
  }
}
// #395
extension AssistantSchema {
  public struct EntitySchema : AssistantSchemas.Entity {
    let _identificador: String
    @usableFromInline
    internal init(_ identifier: String) { _identificador = identifier }
  }
  public init(_ schema: some AssistantSchemas.Entity) { _identificador = _mosIdentificadorDoEsquema(schema) }
}
// #396
extension AssistantSchema {
  public struct EnumSchema : AssistantSchemas.Enum {
    let _identificador: String
    @usableFromInline
    internal init(_ identifier: String) { _identificador = identifier }
  }
  public init(_ schema: some AssistantSchemas.Enum) { _identificador = _mosIdentificadorDoEsquema(schema) }
}
// #397
extension AssistantSchema {
  public struct IntentSchema : AssistantSchemas.Intent {
    let _identificador: String
    @usableFromInline
    internal init(_ identifier: String) { _identificador = identifier }
  }
  public init(_ schema: some AssistantSchemas.Intent) { _identificador = _mosIdentificadorDoEsquema(schema) }
}
