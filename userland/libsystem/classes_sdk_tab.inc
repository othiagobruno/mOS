/* Classes públicas do SDK sem implementação no mOS (onda 4, cauda dos frameworks pequenos) — gerado das assinaturas
 * dos headers do MacOSX.sdk (nome, superclasse, propriedades com tipo e atributos, inits e fábricas com os tipos e os
 * nomes dos parâmetros). Não edite à mão: o gerador está descrito no cabeçalho de classes_sdk_tab.c. */

/* ---------------------------------------------------------------- AVFAudio */
cx_class_t AVMusicEvent_c __asm__("OBJC_CLASS_$_AVMusicEvent"), AVMusicEvent_m __asm__("OBJC_METACLASS_$_AVMusicEvent");
static const char *const P_AVMusicEvent[] = {0};
static const char *const M_AVMusicEvent[] = {0};
cx_class_t AVAUPresetEvent_c __asm__("OBJC_CLASS_$_AVAUPresetEvent"), AVAUPresetEvent_m __asm__("OBJC_METACLASS_$_AVAUPresetEvent");
static const char *const P_AVAUPresetEvent[] = {"w-I:scope", "w-I:element", "rco:presetDictionary", 0};
static const char *const M_AVAUPresetEvent[] = {"-initWithScope:element:dictionary:|IIo|scope,element,presetDictionary", 0};
cx_class_t AVAudioEnvironmentDistanceAttenuationParameters_c __asm__("OBJC_CLASS_$_AVAudioEnvironmentDistanceAttenuationParameters"), AVAudioEnvironmentDistanceAttenuationParameters_m __asm__("OBJC_METACLASS_$_AVAudioEnvironmentDistanceAttenuationParameters");
static const char *const P_AVAudioEnvironmentDistanceAttenuationParameters[] = {"w-q:distanceAttenuationModel", "w-f:referenceDistance", "w-f:maximumDistance", "w-f:rolloffFactor", 0};
static const char *const M_AVAudioEnvironmentDistanceAttenuationParameters[] = {0};
cx_class_t AVAudioEnvironmentNode_c __asm__("OBJC_CLASS_$_AVAudioEnvironmentNode"), AVAudioEnvironmentNode_m __asm__("OBJC_METACLASS_$_AVAudioEnvironmentNode");
static const char *const P_AVAudioEnvironmentNode[] = {"w-q:outputType", "w-f:outputVolume", "r-Q:nextAvailableInputBus", "r-o:distanceAttenuationParameters", "r-o:reverbParameters", "r-o:applicableRenderingAlgorithms", "w-B:listenerHeadTrackingEnabled:isListenerHeadTrackingEnabled", 0};
static const char *const M_AVAudioEnvironmentNode[] = {0};
cx_class_t AVAudioEnvironmentReverbParameters_c __asm__("OBJC_CLASS_$_AVAudioEnvironmentReverbParameters"), AVAudioEnvironmentReverbParameters_m __asm__("OBJC_METACLASS_$_AVAudioEnvironmentReverbParameters");
static const char *const P_AVAudioEnvironmentReverbParameters[] = {"w-B:enable", "w-f:level", "r-o:filterParameters", 0};
static const char *const M_AVAudioEnvironmentReverbParameters[] = {0};
cx_class_t AVAudioMixingDestination_c __asm__("OBJC_CLASS_$_AVAudioMixingDestination"), AVAudioMixingDestination_m __asm__("OBJC_METACLASS_$_AVAudioMixingDestination");
static const char *const P_AVAudioMixingDestination[] = {"r-o:connectionPoint", 0};
static const char *const M_AVAudioMixingDestination[] = {0};
cx_class_t AVAudioRoutingArbiter_c __asm__("OBJC_CLASS_$_AVAudioRoutingArbiter"), AVAudioRoutingArbiter_m __asm__("OBJC_METACLASS_$_AVAudioRoutingArbiter");
static const char *const P_AVAudioRoutingArbiter[] = {0};
static const char *const M_AVAudioRoutingArbiter[] = {0};
cx_class_t AVAudioSequencer_c __asm__("OBJC_CLASS_$_AVAudioSequencer"), AVAudioSequencer_m __asm__("OBJC_METACLASS_$_AVAudioSequencer");
static const char *const P_AVAudioSequencer[] = {"r-o:tracks", "r-o:tempoTrack", "r-o:userInfo", "w-d:currentPositionInSeconds", "w-d:currentPositionInBeats", "r-B:playing:isPlaying", "w-f:rate", 0};
static const char *const M_AVAudioSequencer[] = {"-initWithAudioEngine:|o|engine", 0};
cx_class_t AVAudioSessionCapability_c __asm__("OBJC_CLASS_$_AVAudioSessionCapability"), AVAudioSessionCapability_m __asm__("OBJC_METACLASS_$_AVAudioSessionCapability");
static const char *const P_AVAudioSessionCapability[] = {"r-B:supported:isSupported", "r-B:enabled:isEnabled", 0};
static const char *const M_AVAudioSessionCapability[] = {0};
cx_class_t AVAudioSessionChannelDescription_c __asm__("OBJC_CLASS_$_AVAudioSessionChannelDescription"), AVAudioSessionChannelDescription_m __asm__("OBJC_METACLASS_$_AVAudioSessionChannelDescription");
static const char *const P_AVAudioSessionChannelDescription[] = {"r-o:channelName", "r-o:owningPortUID", "r-Q:channelNumber", 0};
static const char *const M_AVAudioSessionChannelDescription[] = {0};
cx_class_t AVAudioSessionDataSourceDescription_c __asm__("OBJC_CLASS_$_AVAudioSessionDataSourceDescription"), AVAudioSessionDataSourceDescription_m __asm__("OBJC_METACLASS_$_AVAudioSessionDataSourceDescription");
static const char *const P_AVAudioSessionDataSourceDescription[] = {"r-o:dataSourceID", "r-o:dataSourceName", "r-o:location", "r-o:orientation", "r-o:supportedPolarPatterns", "r-o:selectedPolarPattern", "r-o:preferredPolarPattern", 0};
static const char *const M_AVAudioSessionDataSourceDescription[] = {0};
cx_class_t AVAudioSessionDeactivationContext_c __asm__("OBJC_CLASS_$_AVAudioSessionDeactivationContext"), AVAudioSessionDeactivationContext_m __asm__("OBJC_METACLASS_$_AVAudioSessionDeactivationContext");
static const char *const P_AVAudioSessionDeactivationContext[] = {"r-q:source", "r-o:interruptionContext", 0};
static const char *const M_AVAudioSessionDeactivationContext[] = {0};
cx_class_t AVAudioSessionInterruptionContext_c __asm__("OBJC_CLASS_$_AVAudioSessionInterruptionContext"), AVAudioSessionInterruptionContext_m __asm__("OBJC_METACLASS_$_AVAudioSessionInterruptionContext");
static const char *const P_AVAudioSessionInterruptionContext[] = {"r-Q:reason", 0};
static const char *const M_AVAudioSessionInterruptionContext[] = {0};
cx_class_t AVAudioSessionPortExtensionBluetoothMicrophone_c __asm__("OBJC_CLASS_$_AVAudioSessionPortExtensionBluetoothMicrophone"), AVAudioSessionPortExtensionBluetoothMicrophone_m __asm__("OBJC_METACLASS_$_AVAudioSessionPortExtensionBluetoothMicrophone");
static const char *const P_AVAudioSessionPortExtensionBluetoothMicrophone[] = {"r-o:highQualityRecording", "r-o:farFieldCapture", 0};
static const char *const M_AVAudioSessionPortExtensionBluetoothMicrophone[] = {0};
cx_class_t AVAudioSessionResumptionContext_c __asm__("OBJC_CLASS_$_AVAudioSessionResumptionContext"), AVAudioSessionResumptionContext_m __asm__("OBJC_METACLASS_$_AVAudioSessionResumptionContext");
static const char *const P_AVAudioSessionResumptionContext[] = {"r-q:recommendation", 0};
static const char *const M_AVAudioSessionResumptionContext[] = {0};
cx_class_t AVAudioUnitComponent_c __asm__("OBJC_CLASS_$_AVAudioUnitComponent"), AVAudioUnitComponent_m __asm__("OBJC_METACLASS_$_AVAudioUnitComponent");
static const char *const P_AVAudioUnitComponent[] = {"r-o:name", "r-o:typeName", "r-o:localizedTypeName", "r-o:manufacturerName", "r-Q:version", "r-o:versionString", "r-o:componentURL", "r-o:availableArchitectures", "r-B:sandboxSafe:isSandboxSafe", "r-B:hasMIDIInput", "r-B:hasMIDIOutput", "wco:userTagNames", "r-o:allTagNames", "r-o:iconURL", "r-o:icon", "r-B:passesAUVal", "r-B:hasCustomView", "r-o:configurationDictionary", 0};
static const char *const M_AVAudioUnitComponent[] = {0};
cx_class_t AVAudioUnitComponentManager_c __asm__("OBJC_CLASS_$_AVAudioUnitComponentManager"), AVAudioUnitComponentManager_m __asm__("OBJC_METACLASS_$_AVAudioUnitComponentManager");
static const char *const P_AVAudioUnitComponentManager[] = {"r-o:tagNames", "r-o:standardLocalizedTagNames", 0};
static const char *const M_AVAudioUnitComponentManager[] = {"*sharedAudioUnitComponentManager||", 0};
cx_class_t AVAudioUnitEQFilterParameters_c __asm__("OBJC_CLASS_$_AVAudioUnitEQFilterParameters"), AVAudioUnitEQFilterParameters_m __asm__("OBJC_METACLASS_$_AVAudioUnitEQFilterParameters");
static const char *const P_AVAudioUnitEQFilterParameters[] = {"w-q:filterType", "w-f:frequency", "w-f:bandwidth", "w-f:gain", "w-B:bypass", 0};
static const char *const M_AVAudioUnitEQFilterParameters[] = {0};
cx_class_t AVAudioUnitGenerator_c __asm__("OBJC_CLASS_$_AVAudioUnitGenerator"), AVAudioUnitGenerator_m __asm__("OBJC_METACLASS_$_AVAudioUnitGenerator");
static const char *const P_AVAudioUnitGenerator[] = {"w-B:bypass", 0};
static const char *const M_AVAudioUnitGenerator[] = {0};
cx_class_t AVAudioUnitMIDIInstrument_c __asm__("OBJC_CLASS_$_AVAudioUnitMIDIInstrument"), AVAudioUnitMIDIInstrument_m __asm__("OBJC_METACLASS_$_AVAudioUnitMIDIInstrument");
static const char *const P_AVAudioUnitMIDIInstrument[] = {0};
static const char *const M_AVAudioUnitMIDIInstrument[] = {0};
cx_class_t AVAudioUnitSampler_c __asm__("OBJC_CLASS_$_AVAudioUnitSampler"), AVAudioUnitSampler_m __asm__("OBJC_METACLASS_$_AVAudioUnitSampler");
static const char *const P_AVAudioUnitSampler[] = {"w-f:stereoPan", "w-f:overallGain", "w-f:masterGain", "w-f:globalTuning", 0};
static const char *const M_AVAudioUnitSampler[] = {0};
cx_class_t AVExtendedNoteOnEvent_c __asm__("OBJC_CLASS_$_AVExtendedNoteOnEvent"), AVExtendedNoteOnEvent_m __asm__("OBJC_METACLASS_$_AVExtendedNoteOnEvent");
static const char *const P_AVExtendedNoteOnEvent[] = {"w-f:midiNote", "w-f:velocity", "w-I:instrumentID", "w-I:groupID", "w-d:duration", 0};
static const char *const M_AVExtendedNoteOnEvent[] = {"-initWithMIDINote:velocity:groupID:duration:|ffId|midiNote,velocity,groupID,duration", "-initWithMIDINote:velocity:instrumentID:groupID:duration:|ffIId|midiNote,velocity,instrumentID,groupID,duration", 0};
cx_class_t AVExtendedTempoEvent_c __asm__("OBJC_CLASS_$_AVExtendedTempoEvent"), AVExtendedTempoEvent_m __asm__("OBJC_METACLASS_$_AVExtendedTempoEvent");
static const char *const P_AVExtendedTempoEvent[] = {"w-d:tempo", 0};
static const char *const M_AVExtendedTempoEvent[] = {"-initWithTempo:|d|tempo", 0};
cx_class_t AVMIDIChannelEvent_c __asm__("OBJC_CLASS_$_AVMIDIChannelEvent"), AVMIDIChannelEvent_m __asm__("OBJC_METACLASS_$_AVMIDIChannelEvent");
static const char *const P_AVMIDIChannelEvent[] = {"w-I:channel", 0};
static const char *const M_AVMIDIChannelEvent[] = {0};
cx_class_t AVMIDIChannelPressureEvent_c __asm__("OBJC_CLASS_$_AVMIDIChannelPressureEvent"), AVMIDIChannelPressureEvent_m __asm__("OBJC_METACLASS_$_AVMIDIChannelPressureEvent");
static const char *const P_AVMIDIChannelPressureEvent[] = {"w-I:pressure", 0};
static const char *const M_AVMIDIChannelPressureEvent[] = {"-initWithChannel:pressure:|II|channel,pressure", 0};
cx_class_t AVMIDIControlChangeEvent_c __asm__("OBJC_CLASS_$_AVMIDIControlChangeEvent"), AVMIDIControlChangeEvent_m __asm__("OBJC_METACLASS_$_AVMIDIControlChangeEvent");
static const char *const P_AVMIDIControlChangeEvent[] = {"r-q:messageType", "r-I:value", 0};
static const char *const M_AVMIDIControlChangeEvent[] = {"-initWithChannel:messageType:value:|IqI|channel,messageType,value", 0};
cx_class_t AVMIDIMetaEvent_c __asm__("OBJC_CLASS_$_AVMIDIMetaEvent"), AVMIDIMetaEvent_m __asm__("OBJC_METACLASS_$_AVMIDIMetaEvent");
static const char *const P_AVMIDIMetaEvent[] = {"r-q:type", 0};
static const char *const M_AVMIDIMetaEvent[] = {"-initWithType:data:|qo|type,data", 0};
cx_class_t AVMIDINoteEvent_c __asm__("OBJC_CLASS_$_AVMIDINoteEvent"), AVMIDINoteEvent_m __asm__("OBJC_METACLASS_$_AVMIDINoteEvent");
static const char *const P_AVMIDINoteEvent[] = {"w-I:channel", "w-I:key", "w-I:velocity", "w-d:duration", 0};
static const char *const M_AVMIDINoteEvent[] = {"-initWithChannel:key:velocity:duration:|IIId|channel,keyNum,velocity,duration", 0};
cx_class_t AVMIDIPitchBendEvent_c __asm__("OBJC_CLASS_$_AVMIDIPitchBendEvent"), AVMIDIPitchBendEvent_m __asm__("OBJC_METACLASS_$_AVMIDIPitchBendEvent");
static const char *const P_AVMIDIPitchBendEvent[] = {"w-I:value", 0};
static const char *const M_AVMIDIPitchBendEvent[] = {"-initWithChannel:value:|II|channel,value", 0};
cx_class_t AVMIDIPlayer_c __asm__("OBJC_CLASS_$_AVMIDIPlayer"), AVMIDIPlayer_m __asm__("OBJC_METACLASS_$_AVMIDIPlayer");
static const char *const P_AVMIDIPlayer[] = {"r-d:duration", "r-B:playing:isPlaying", "w-f:rate", "w-d:currentPosition", 0};
static const char *const M_AVMIDIPlayer[] = {0};
cx_class_t AVMIDIPolyPressureEvent_c __asm__("OBJC_CLASS_$_AVMIDIPolyPressureEvent"), AVMIDIPolyPressureEvent_m __asm__("OBJC_METACLASS_$_AVMIDIPolyPressureEvent");
static const char *const P_AVMIDIPolyPressureEvent[] = {"w-I:key", "w-I:pressure", 0};
static const char *const M_AVMIDIPolyPressureEvent[] = {"-initWithChannel:key:pressure:|III|channel,key,pressure", 0};
cx_class_t AVMIDIProgramChangeEvent_c __asm__("OBJC_CLASS_$_AVMIDIProgramChangeEvent"), AVMIDIProgramChangeEvent_m __asm__("OBJC_METACLASS_$_AVMIDIProgramChangeEvent");
static const char *const P_AVMIDIProgramChangeEvent[] = {"w-I:programNumber", 0};
static const char *const M_AVMIDIProgramChangeEvent[] = {"-initWithChannel:programNumber:|II|channel,programNumber", 0};
cx_class_t AVMIDISysexEvent_c __asm__("OBJC_CLASS_$_AVMIDISysexEvent"), AVMIDISysexEvent_m __asm__("OBJC_METACLASS_$_AVMIDISysexEvent");
static const char *const P_AVMIDISysexEvent[] = {"r-I:sizeInBytes", 0};
static const char *const M_AVMIDISysexEvent[] = {"-initWithData:|o|data", 0};
cx_class_t AVMusicTrack_c __asm__("OBJC_CLASS_$_AVMusicTrack"), AVMusicTrack_m __asm__("OBJC_METACLASS_$_AVMusicTrack");
static const char *const P_AVMusicTrack[] = {"w-o:destinationAudioUnit", "w-I:destinationMIDIEndpoint", "w-B:loopingEnabled:isLoopingEnabled", "w-q:numberOfLoops", "w-d:offsetTime", "w-B:muted:isMuted", "w-B:soloed:isSoloed", "w-d:lengthInBeats", "w-d:lengthInSeconds", "r-Q:timeResolution", "w-B:usesAutomatedParameters", 0};
static const char *const M_AVMusicTrack[] = {0};
cx_class_t AVMusicUserEvent_c __asm__("OBJC_CLASS_$_AVMusicUserEvent"), AVMusicUserEvent_m __asm__("OBJC_METACLASS_$_AVMusicUserEvent");
static const char *const P_AVMusicUserEvent[] = {"r-I:sizeInBytes", 0};
static const char *const M_AVMusicUserEvent[] = {"-initWithData:|o|data", 0};
cx_class_t AVParameterEvent_c __asm__("OBJC_CLASS_$_AVParameterEvent"), AVParameterEvent_m __asm__("OBJC_METACLASS_$_AVParameterEvent");
static const char *const P_AVParameterEvent[] = {"w-I:parameterID", "w-I:scope", "w-I:element", "w-f:value", 0};
static const char *const M_AVParameterEvent[] = {"-initWithParameterID:scope:element:value:|IIIf|parameterID,scope,element,value", 0};
cx_class_t AVSpeechSynthesisMarker_c __asm__("OBJC_CLASS_$_AVSpeechSynthesisMarker"), AVSpeechSynthesisMarker_m __asm__("OBJC_METACLASS_$_AVSpeechSynthesisMarker");
static const char *const P_AVSpeechSynthesisMarker[] = {"w-q:mark", "w-Q:byteSampleOffset", "w-R:textRange", "wco:bookmarkName", "wco:phoneme", 0};
static const char *const M_AVSpeechSynthesisMarker[] = {"-initWithMarkerType:forTextRange:atByteSampleOffset:|qRQ|type,range,byteSampleOffset", "-initWithWordRange:atByteSampleOffset:|Rq|range,byteSampleOffset", "-initWithSentenceRange:atByteSampleOffset:|Rq|range,byteSampleOffset", "-initWithParagraphRange:atByteSampleOffset:|Rq|range,byteSampleOffset", "-initWithPhonemeString:atByteSampleOffset:|oq|phoneme,byteSampleOffset", "-initWithBookmarkName:atByteSampleOffset:|oq|mark,byteSampleOffset", 0};
cx_class_t AVSpeechSynthesisProviderAudioUnit_c __asm__("OBJC_CLASS_$_AVSpeechSynthesisProviderAudioUnit"), AVSpeechSynthesisProviderAudioUnit_m __asm__("OBJC_METACLASS_$_AVSpeechSynthesisProviderAudioUnit");
static const char *const P_AVSpeechSynthesisProviderAudioUnit[] = {"w-o:speechVoices", "w-k:speechSynthesisOutputMetadataBlock", 0};
static const char *const M_AVSpeechSynthesisProviderAudioUnit[] = {0};
cx_class_t AVSpeechSynthesisProviderRequest_c __asm__("OBJC_CLASS_$_AVSpeechSynthesisProviderRequest"), AVSpeechSynthesisProviderRequest_m __asm__("OBJC_METACLASS_$_AVSpeechSynthesisProviderRequest");
static const char *const P_AVSpeechSynthesisProviderRequest[] = {"r-o:ssmlRepresentation", "r-o:voice", 0};
static const char *const M_AVSpeechSynthesisProviderRequest[] = {"-initWithSSMLRepresentation:voice:|oo|text,voice", 0};
cx_class_t AVSpeechSynthesisProviderVoice_c __asm__("OBJC_CLASS_$_AVSpeechSynthesisProviderVoice"), AVSpeechSynthesisProviderVoice_m __asm__("OBJC_METACLASS_$_AVSpeechSynthesisProviderVoice");
static const char *const P_AVSpeechSynthesisProviderVoice[] = {"r-o:name", "r-o:identifier", "r-o:primaryLanguages", "r-o:supportedLanguages", "w-q:voiceSize", "w-o:version", "w-q:gender", "w-q:age", 0};
static const char *const M_AVSpeechSynthesisProviderVoice[] = {"-initWithName:identifier:primaryLanguages:supportedLanguages:|oooo|name,identifier,primaryLanguages,supportedLanguages", 0};

/* ---------------------------------------------------------------- Accessibility */
cx_class_t AXBrailleMap_c __asm__("OBJC_CLASS_$_AXBrailleMap"), AXBrailleMap_m __asm__("OBJC_METACLASS_$_AXBrailleMap");
static const char *const P_AXBrailleMap[] = {"r-P:dimensions", 0};
static const char *const M_AXBrailleMap[] = {0};
cx_class_t AXBrailleTable_c __asm__("OBJC_CLASS_$_AXBrailleTable"), AXBrailleTable_m __asm__("OBJC_METACLASS_$_AXBrailleTable");
static const char *const P_AXBrailleTable[] = {"r-o:identifier", "r-o:localizedName", "r-o:providerIdentifier", "r-o:localizedProviderName", "r-o:language", "r-o:locales", "r-B:isEightDot", 0};
static const char *const M_AXBrailleTable[] = {"+defaultTableForLocale:|o|locale", "-initWithIdentifier:|o|identifier", 0};
cx_class_t AXBrailleTranslationResult_c __asm__("OBJC_CLASS_$_AXBrailleTranslationResult"), AXBrailleTranslationResult_m __asm__("OBJC_METACLASS_$_AXBrailleTranslationResult");
static const char *const P_AXBrailleTranslationResult[] = {"r-o:resultString", "r-o:locationMap", 0};
static const char *const M_AXBrailleTranslationResult[] = {0};
cx_class_t AXBrailleTranslator_c __asm__("OBJC_CLASS_$_AXBrailleTranslator"), AXBrailleTranslator_m __asm__("OBJC_METACLASS_$_AXBrailleTranslator");
static const char *const P_AXBrailleTranslator[] = {0};
static const char *const M_AXBrailleTranslator[] = {"-initWithBrailleTable:|o|brailleTable", 0};
cx_class_t AXCategoricalDataAxisDescriptor_c __asm__("OBJC_CLASS_$_AXCategoricalDataAxisDescriptor"), AXCategoricalDataAxisDescriptor_m __asm__("OBJC_METACLASS_$_AXCategoricalDataAxisDescriptor");
static const char *const P_AXCategoricalDataAxisDescriptor[] = {"wco:categoryOrder", 0};
static const char *const M_AXCategoricalDataAxisDescriptor[] = {"-initWithTitle:categoryOrder:|oo|title,categoryOrder", "-initWithAttributedTitle:categoryOrder:|oo|attributedTitle,categoryOrder", 0};
cx_class_t AXChartDescriptor_c __asm__("OBJC_CLASS_$_AXChartDescriptor"), AXChartDescriptor_m __asm__("OBJC_METACLASS_$_AXChartDescriptor");
static const char *const P_AXChartDescriptor[] = {"wco:title", "wco:attributedTitle", "wco:summary", "w-q:contentDirection", "w-4:contentFrame", "wco:series", "w-o:xAxis", "w-o:yAxis", "wco:additionalAxes", 0};
static const char *const M_AXChartDescriptor[] = {0};
cx_class_t AXDataPoint_c __asm__("OBJC_CLASS_$_AXDataPoint"), AXDataPoint_m __asm__("OBJC_METACLASS_$_AXDataPoint");
static const char *const P_AXDataPoint[] = {"wco:xValue", "wco:yValue", "wco:additionalValues", "wco:label", "wco:attributedLabel", 0};
static const char *const M_AXDataPoint[] = {"-initWithX:y:|oo|xValue,yValue", "-initWithX:y:additionalValues:|ooo|xValue,yValue,additionalValues", "-initWithX:y:additionalValues:label:|oooo|xValue,yValue,additionalValues,label", 0};
cx_class_t AXDataPointValue_c __asm__("OBJC_CLASS_$_AXDataPointValue"), AXDataPointValue_m __asm__("OBJC_METACLASS_$_AXDataPointValue");
static const char *const P_AXDataPointValue[] = {"w-d:number", "wco:category", 0};
static const char *const M_AXDataPointValue[] = {"+valueWithNumber:|d|number", "+valueWithCategory:|o|category", 0};
cx_class_t AXDataSeriesDescriptor_c __asm__("OBJC_CLASS_$_AXDataSeriesDescriptor"), AXDataSeriesDescriptor_m __asm__("OBJC_METACLASS_$_AXDataSeriesDescriptor");
static const char *const P_AXDataSeriesDescriptor[] = {"wco:name", "wco:attributedName", "w-B:isContinuous", "wco:dataPoints", 0};
static const char *const M_AXDataSeriesDescriptor[] = {"-initWithName:isContinuous:dataPoints:|oBo|name,isContinuous,dataPoints", "-initWithAttributedName:isContinuous:dataPoints:|oBo|attributedName,isContinuous,dataPoints", 0};
cx_class_t AXLiveAudioGraph_c __asm__("OBJC_CLASS_$_AXLiveAudioGraph"), AXLiveAudioGraph_m __asm__("OBJC_METACLASS_$_AXLiveAudioGraph");
static const char *const P_AXLiveAudioGraph[] = {0};
static const char *const M_AXLiveAudioGraph[] = {0};
cx_class_t AXMathExpression_c __asm__("OBJC_CLASS_$_AXMathExpression"), AXMathExpression_m __asm__("OBJC_METACLASS_$_AXMathExpression");
static const char *const P_AXMathExpression[] = {0};
static const char *const M_AXMathExpression[] = {0};
cx_class_t AXMathExpressionFenced_c __asm__("OBJC_CLASS_$_AXMathExpressionFenced"), AXMathExpressionFenced_m __asm__("OBJC_METACLASS_$_AXMathExpressionFenced");
static const char *const P_AXMathExpressionFenced[] = {"r-o:expressions", "r-o:openString", "r-o:closeString", 0};
static const char *const M_AXMathExpressionFenced[] = {"-initWithExpressions:openString:closeString:|ooo|expressions,openString,closeString", 0};
cx_class_t AXMathExpressionFraction_c __asm__("OBJC_CLASS_$_AXMathExpressionFraction"), AXMathExpressionFraction_m __asm__("OBJC_METACLASS_$_AXMathExpressionFraction");
static const char *const P_AXMathExpressionFraction[] = {"r-o:numeratorExpression", "r-o:denimonatorExpression", 0};
static const char *const M_AXMathExpressionFraction[] = {"-initWithNumeratorExpression:denimonatorExpression:|oo|numeratorExpression,denimonatorExpression", 0};
cx_class_t AXMathExpressionIdentifier_c __asm__("OBJC_CLASS_$_AXMathExpressionIdentifier"), AXMathExpressionIdentifier_m __asm__("OBJC_METACLASS_$_AXMathExpressionIdentifier");
static const char *const P_AXMathExpressionIdentifier[] = {"r-o:content", 0};
static const char *const M_AXMathExpressionIdentifier[] = {"-initWithContent:|o|content", 0};
cx_class_t AXMathExpressionMultiscript_c __asm__("OBJC_CLASS_$_AXMathExpressionMultiscript"), AXMathExpressionMultiscript_m __asm__("OBJC_METACLASS_$_AXMathExpressionMultiscript");
static const char *const P_AXMathExpressionMultiscript[] = {"r-o:baseExpression", "r-o:prescriptExpressions", "r-o:postscriptExpressions", 0};
static const char *const M_AXMathExpressionMultiscript[] = {"-initWithBaseExpression:prescriptExpressions:postscriptExpressions:|ooo|baseExpression,prescriptExpressions,postscriptExpressions", 0};
cx_class_t AXMathExpressionNumber_c __asm__("OBJC_CLASS_$_AXMathExpressionNumber"), AXMathExpressionNumber_m __asm__("OBJC_METACLASS_$_AXMathExpressionNumber");
static const char *const P_AXMathExpressionNumber[] = {"r-o:content", 0};
static const char *const M_AXMathExpressionNumber[] = {"-initWithContent:|o|content", 0};
cx_class_t AXMathExpressionOperator_c __asm__("OBJC_CLASS_$_AXMathExpressionOperator"), AXMathExpressionOperator_m __asm__("OBJC_METACLASS_$_AXMathExpressionOperator");
static const char *const P_AXMathExpressionOperator[] = {"r-o:content", 0};
static const char *const M_AXMathExpressionOperator[] = {"-initWithContent:|o|content", 0};
cx_class_t AXMathExpressionRoot_c __asm__("OBJC_CLASS_$_AXMathExpressionRoot"), AXMathExpressionRoot_m __asm__("OBJC_METACLASS_$_AXMathExpressionRoot");
static const char *const P_AXMathExpressionRoot[] = {"r-o:radicandExpressions", "r-o:rootIndexExpression", 0};
static const char *const M_AXMathExpressionRoot[] = {"-initWithRadicandExpressions:rootIndexExpression:|oo|radicandExpressions,rootIndexExpression", 0};
cx_class_t AXMathExpressionRow_c __asm__("OBJC_CLASS_$_AXMathExpressionRow"), AXMathExpressionRow_m __asm__("OBJC_METACLASS_$_AXMathExpressionRow");
static const char *const P_AXMathExpressionRow[] = {"r-o:expressions", 0};
static const char *const M_AXMathExpressionRow[] = {"-initWithExpressions:|o|expressions", 0};
cx_class_t AXMathExpressionSubSuperscript_c __asm__("OBJC_CLASS_$_AXMathExpressionSubSuperscript"), AXMathExpressionSubSuperscript_m __asm__("OBJC_METACLASS_$_AXMathExpressionSubSuperscript");
static const char *const P_AXMathExpressionSubSuperscript[] = {"r-o:baseExpression", "r-o:subscriptExpressions", "r-o:superscriptExpressions", 0};
static const char *const M_AXMathExpressionSubSuperscript[] = {"-initWithBaseExpression:subscriptExpressions:superscriptExpressions:|ooo|baseExpression,subscriptExpressions,superscriptExpressions", 0};
cx_class_t AXMathExpressionTable_c __asm__("OBJC_CLASS_$_AXMathExpressionTable"), AXMathExpressionTable_m __asm__("OBJC_METACLASS_$_AXMathExpressionTable");
static const char *const P_AXMathExpressionTable[] = {"r-o:expressions", 0};
static const char *const M_AXMathExpressionTable[] = {"-initWithExpressions:|o|expressions", 0};
cx_class_t AXMathExpressionTableCell_c __asm__("OBJC_CLASS_$_AXMathExpressionTableCell"), AXMathExpressionTableCell_m __asm__("OBJC_METACLASS_$_AXMathExpressionTableCell");
static const char *const P_AXMathExpressionTableCell[] = {"r-o:expressions", 0};
static const char *const M_AXMathExpressionTableCell[] = {"-initWithExpressions:|o|expressions", 0};
cx_class_t AXMathExpressionTableRow_c __asm__("OBJC_CLASS_$_AXMathExpressionTableRow"), AXMathExpressionTableRow_m __asm__("OBJC_METACLASS_$_AXMathExpressionTableRow");
static const char *const P_AXMathExpressionTableRow[] = {"r-o:expressions", 0};
static const char *const M_AXMathExpressionTableRow[] = {"-initWithExpressions:|o|expressions", 0};
cx_class_t AXMathExpressionText_c __asm__("OBJC_CLASS_$_AXMathExpressionText"), AXMathExpressionText_m __asm__("OBJC_METACLASS_$_AXMathExpressionText");
static const char *const P_AXMathExpressionText[] = {"r-o:content", 0};
static const char *const M_AXMathExpressionText[] = {"-initWithContent:|o|content", 0};
cx_class_t AXMathExpressionUnderOver_c __asm__("OBJC_CLASS_$_AXMathExpressionUnderOver"), AXMathExpressionUnderOver_m __asm__("OBJC_METACLASS_$_AXMathExpressionUnderOver");
static const char *const P_AXMathExpressionUnderOver[] = {"r-o:baseExpression", "r-o:underExpression", "r-o:overExpression", 0};
static const char *const M_AXMathExpressionUnderOver[] = {"-initWithBaseExpression:underExpression:overExpression:|ooo|baseExpression,underExpression,overExpression", 0};
cx_class_t AXNumericDataAxisDescriptor_c __asm__("OBJC_CLASS_$_AXNumericDataAxisDescriptor"), AXNumericDataAxisDescriptor_m __asm__("OBJC_METACLASS_$_AXNumericDataAxisDescriptor");
static const char *const P_AXNumericDataAxisDescriptor[] = {"w-q:scaleType", "w-d:lowerBound", "w-d:upperBound", "w-k:valueDescriptionProvider", "wco:gridlinePositions", 0};
static const char *const M_AXNumericDataAxisDescriptor[] = {"-initWithTitle:lowerBound:upperBound:gridlinePositions:valueDescriptionProvider:|oddok|title,lowerbound,upperBound,gridlinePositions,valueDescriptionProvider", "-initWithAttributedTitle:lowerBound:upperBound:gridlinePositions:valueDescriptionProvider:|oddok|attributedTitle,lowerbound,upperBound,gridlinePositions,valueDescriptionProvider", 0};
cx_class_t AXRequest_c __asm__("OBJC_CLASS_$_AXRequest"), AXRequest_m __asm__("OBJC_METACLASS_$_AXRequest");
static const char *const P_AXRequest[] = {0};
static const char *const M_AXRequest[] = {0};

/* ---------------------------------------------------------------- Accounts */
cx_class_t ACAccount_c __asm__("OBJC_CLASS_$_ACAccount"), ACAccount_m __asm__("OBJC_METACLASS_$_ACAccount");
static const char *const P_ACAccount[] = {"r-o:identifier", "w-o:accountType", "wco:accountDescription", "wco:username", "r-o:userFullName", "w-o:credential", 0};
static const char *const M_ACAccount[] = {"-initWithAccountType:|o|type", 0};
cx_class_t ACAccountCredential_c __asm__("OBJC_CLASS_$_ACAccountCredential"), ACAccountCredential_m __asm__("OBJC_METACLASS_$_ACAccountCredential");
static const char *const P_ACAccountCredential[] = {"wco:oauthToken", 0};
static const char *const M_ACAccountCredential[] = {"-initWithOAuthToken:tokenSecret:|oo|token,secret", "-initWithOAuth2Token:refreshToken:expiryDate:|ooo|token,refreshToken,expiryDate", 0};
cx_class_t ACAccountStore_c __asm__("OBJC_CLASS_$_ACAccountStore"), ACAccountStore_m __asm__("OBJC_METACLASS_$_ACAccountStore");
static const char *const P_ACAccountStore[] = {"r-o:accounts", 0};
static const char *const M_ACAccountStore[] = {0};
cx_class_t ACAccountType_c __asm__("OBJC_CLASS_$_ACAccountType"), ACAccountType_m __asm__("OBJC_METACLASS_$_ACAccountType");
static const char *const P_ACAccountType[] = {"r-o:accountTypeDescription", "r-o:identifier", "r-B:accessGranted", 0};
static const char *const M_ACAccountType[] = {0};

/* ---------------------------------------------------------------- AppTrackingTransparency */
cx_class_t ATTrackingManager_c __asm__("OBJC_CLASS_$_ATTrackingManager"), ATTrackingManager_m __asm__("OBJC_METACLASS_$_ATTrackingManager");
static const char *const P_ATTrackingManager[] = {0};
static const char *const M_ATTrackingManager[] = {0};

/* ---------------------------------------------------------------- AppleScriptKit */
cx_class_t ASKPluginObject_c __asm__("OBJC_CLASS_$_ASKPluginObject"), ASKPluginObject_m __asm__("OBJC_METACLASS_$_ASKPluginObject");
static const char *const P_ASKPluginObject[] = {0};
static const char *const M_ASKPluginObject[] = {0};

/* ---------------------------------------------------------------- AudioVideoBridging */
cx_class_t AVB1722ControlInterface_c __asm__("OBJC_CLASS_$_AVB1722ControlInterface"), AVB1722ControlInterface_m __asm__("OBJC_METACLASS_$_AVB1722ControlInterface");
static const char *const P_AVB1722ControlInterface[] = {"rco:interfaceName", "r-o:interface", 0};
static const char *const M_AVB1722ControlInterface[] = {"-initWithInterfaceName:|o|anInterfaceName", "-initWithInterface:|o|anInterface", 0};
cx_class_t AVB17221ACMPInterface_c __asm__("OBJC_CLASS_$_AVB17221ACMPInterface"), AVB17221ACMPInterface_m __asm__("OBJC_METACLASS_$_AVB17221ACMPInterface");
static const char *const P_AVB17221ACMPInterface[] = {"rco:multicastDestinationAddress", 0};
static const char *const M_AVB17221ACMPInterface[] = {"+ACMPInterfaceWithInterface:|o|anInterface", "+ACMPInterfaceWithInterfaceNamed:|o|anInterfaceName", 0};
cx_class_t AVB17221ACMPMessage_c __asm__("OBJC_CLASS_$_AVB17221ACMPMessage"), AVB17221ACMPMessage_m __asm__("OBJC_METACLASS_$_AVB17221ACMPMessage");
static const char *const P_AVB17221ACMPMessage[] = {"w-Q:messageType", "w-Q:status", "w-Q:streamID", "w-Q:controllerEntityID", "w-Q:talkerEntityID", "w-Q:listenerEntityID", "w-S:talkerUniqueID", "w-S:listenerUniqueID", "wco:destinationMAC", "w-S:connectionCount", "w-S:sequenceID", "w-Q:flags", "w-S:vlanID", "w-S:connectedListenersEntries", "w-B:connectedListenersEntriesValid", "w-Q:ipFlags", "w-S:sourcePort", "w-S:destinationPort", "wco:sourceIPAddress", "wco:destinationIPAddress", "wco:sourceMAC", 0};
static const char *const M_AVB17221ACMPMessage[] = {0};
cx_class_t AVB17221AECPMessage_c __asm__("OBJC_CLASS_$_AVB17221AECPMessage"), AVB17221AECPMessage_m __asm__("OBJC_METACLASS_$_AVB17221AECPMessage");
static const char *const P_AVB17221AECPMessage[] = {"w-Q:messageType", "w-Q:status", "w-Q:targetEntityID", "w-Q:controllerEntityID", "w-S:sequenceID", "wco:sourceMAC", 0};
static const char *const M_AVB17221AECPMessage[] = {0};
cx_class_t AVB17221AECPAEMMessage_c __asm__("OBJC_CLASS_$_AVB17221AECPAEMMessage"), AVB17221AECPAEMMessage_m __asm__("OBJC_METACLASS_$_AVB17221AECPAEMMessage");
static const char *const P_AVB17221AECPAEMMessage[] = {"w-Q:commandType", "w-B:unsolicited:isUnsolicited", "w-B:controllerRequest:isControllerRequest", "wco:commandSpecificData", 0};
static const char *const M_AVB17221AECPAEMMessage[] = {"+commandMessage||", "+responseMessage||", "+responseMessageFromCommandMessage:|o|commandMessage", 0};
cx_class_t AVB17221AECPAVCMessage_c __asm__("OBJC_CLASS_$_AVB17221AECPAVCMessage"), AVB17221AECPAVCMessage_m __asm__("OBJC_METACLASS_$_AVB17221AECPAVCMessage");
static const char *const P_AVB17221AECPAVCMessage[] = {"wco:commandResponse", 0};
static const char *const M_AVB17221AECPAVCMessage[] = {0};
cx_class_t AVB17221AECPAddressAccessMessage_c __asm__("OBJC_CLASS_$_AVB17221AECPAddressAccessMessage"), AVB17221AECPAddressAccessMessage_m __asm__("OBJC_METACLASS_$_AVB17221AECPAddressAccessMessage");
static const char *const P_AVB17221AECPAddressAccessMessage[] = {"wco:tlvs", 0};
static const char *const M_AVB17221AECPAddressAccessMessage[] = {"+commandMessage||", "+responseMessage||", 0};
cx_class_t AVB17221AECPAddressAccessTLV_c __asm__("OBJC_CLASS_$_AVB17221AECPAddressAccessTLV"), AVB17221AECPAddressAccessTLV_m __asm__("OBJC_METACLASS_$_AVB17221AECPAddressAccessTLV");
static const char *const P_AVB17221AECPAddressAccessTLV[] = {"w-Q:mode", "w-Q:address", "wco:memoryData", 0};
static const char *const M_AVB17221AECPAddressAccessTLV[] = {0};
cx_class_t AVB17221AECPInterface_c __asm__("OBJC_CLASS_$_AVB17221AECPInterface"), AVB17221AECPInterface_m __asm__("OBJC_METACLASS_$_AVB17221AECPInterface");
static const char *const P_AVB17221AECPInterface[] = {0};
static const char *const M_AVB17221AECPInterface[] = {"+AECPInterfaceWithInterface:|o|anInterface", "+AECPInterfaceWithInterfaceNamed:|o|anInterfaceName", 0};
cx_class_t AVB17221AECPVendorMessage_c __asm__("OBJC_CLASS_$_AVB17221AECPVendorMessage"), AVB17221AECPVendorMessage_m __asm__("OBJC_METACLASS_$_AVB17221AECPVendorMessage");
static const char *const P_AVB17221AECPVendorMessage[] = {"w-Q:protocolID", "wco:protocolSpecificData", 0};
static const char *const M_AVB17221AECPVendorMessage[] = {0};
cx_class_t AVB17221Entity_c __asm__("OBJC_CLASS_$_AVB17221Entity"), AVB17221Entity_m __asm__("OBJC_METACLASS_$_AVB17221Entity");
static const char *const P_AVB17221Entity[] = {"w-B:localEntity", "w-C:timeToLive", "w-Q:entityID", "w-Q:entityModelID", "w-Q:entityCapabilities", "w-S:talkerStreamSources", "w-Q:talkerCapabilities", "w-S:listenerStreamSinks", "w-Q:listenerCapabilities", "w-Q:controllerCapabilities", "w-I:availableIndex", "w-Q:gPTPGrandmasterID", "w-C:gPTPDomainNumber", "w-S:identifyControlIndex", "w-S:interfaceIndex", "w-Q:associationID", "w-S:currentConfigurationIndex", "wco:macAddresses", "w-o:entityDiscovery", 0};
static const char *const M_AVB17221Entity[] = {0};
cx_class_t AVB17221EntityDiscovery_c __asm__("OBJC_CLASS_$_AVB17221EntityDiscovery"), AVB17221EntityDiscovery_m __asm__("OBJC_METACLASS_$_AVB17221EntityDiscovery");
static const char *const P_AVB17221EntityDiscovery[] = {"wco:interfaceName", "r-o:interface", "w-o:discoveryDelegate", 0};
static const char *const M_AVB17221EntityDiscovery[] = {"-initWithInterfaceName:|o|anInterfaceName", 0};
cx_class_t AVBCentralManager_c __asm__("OBJC_CLASS_$_AVBCentralManager"), AVBCentralManager_m __asm__("OBJC_METACLASS_$_AVBCentralManager");
static const char *const P_AVBCentralManager[] = {0};
static const char *const M_AVBCentralManager[] = {0};
cx_class_t AVBInterface_c __asm__("OBJC_CLASS_$_AVBInterface"), AVBInterface_m __asm__("OBJC_METACLASS_$_AVBInterface");
static const char *const P_AVBInterface[] = {"rco:interfaceName", "r-o:entityDiscovery", "r-o:aecp", "r-o:acmp", 0};
static const char *const M_AVBInterface[] = {"-initWithInterfaceName:|o|anInterfaceName", 0};
cx_class_t AVBEthernetInterface_c __asm__("OBJC_CLASS_$_AVBEthernetInterface"), AVBEthernetInterface_m __asm__("OBJC_METACLASS_$_AVBEthernetInterface");
static const char *const P_AVBEthernetInterface[] = {0};
static const char *const M_AVBEthernetInterface[] = {0};
cx_class_t AVBIPAddress_c __asm__("OBJC_CLASS_$_AVBIPAddress"), AVBIPAddress_m __asm__("OBJC_METACLASS_$_AVBIPAddress");
static const char *const P_AVBIPAddress[] = {"r-B:representsIPv4Address", "wco:ipv6Address", "w-I:ipv4Address", "wco:stringRepresentation", 0};
static const char *const M_AVBIPAddress[] = {"-initWithIPv6AddressData:|o|ipv6Address", "-initWithIPv4Address:|I|ipv4Address", 0};
cx_class_t AVBMACAddress_c __asm__("OBJC_CLASS_$_AVBMACAddress"), AVBMACAddress_m __asm__("OBJC_METACLASS_$_AVBMACAddress");
static const char *const P_AVBMACAddress[] = {"wco:dataRepresentation", "wco:stringRepresentation", "w-B:multicast:isMulticast", 0};
static const char *const M_AVBMACAddress[] = {0};

/* ---------------------------------------------------------------- BackgroundAssets */
cx_class_t BAAppExtensionInfo_c __asm__("OBJC_CLASS_$_BAAppExtensionInfo"), BAAppExtensionInfo_m __asm__("OBJC_METACLASS_$_BAAppExtensionInfo");
static const char *const P_BAAppExtensionInfo[] = {"r-o:restrictedDownloadSizeRemaining", "r-o:restrictedEssentialDownloadSizeRemaining", 0};
static const char *const M_BAAppExtensionInfo[] = {0};
cx_class_t BAAssetPack_c __asm__("OBJC_CLASS_$_BAAssetPack"), BAAssetPack_m __asm__("OBJC_METACLASS_$_BAAssetPack");
static const char *const P_BAAssetPack[] = {"rco:identifier", "r-q:downloadSize", "r-q:version", "rco:language", "rco:userInfo", 0};
static const char *const M_BAAssetPack[] = {0};
cx_class_t BAAssetPackManager_c __asm__("OBJC_CLASS_$_BAAssetPackManager"), BAAssetPackManager_m __asm__("OBJC_METACLASS_$_BAAssetPackManager");
static const char *const P_BAAssetPackManager[] = {"w-o:delegate", "wco:resolvedLanguage", 0};
static const char *const M_BAAssetPackManager[] = {0};
cx_class_t BAAssetPackManifest_c __asm__("OBJC_CLASS_$_BAAssetPackManifest"), BAAssetPackManifest_m __asm__("OBJC_METACLASS_$_BAAssetPackManifest");
static const char *const P_BAAssetPackManifest[] = {"rco:assetPacks", "rco:primaryLanguage", "rco:availableLanguages", "rco:resolvedLanguage", "rco:localizedAssetPacks", 0};
static const char *const M_BAAssetPackManifest[] = {0};
cx_class_t BADownload_c __asm__("OBJC_CLASS_$_BADownload"), BADownload_m __asm__("OBJC_METACLASS_$_BADownload");
static const char *const P_BADownload[] = {"r-q:state", "r-o:identifier", "r-o:uniqueIdentifier", "r-q:priority", "r-B:isEssential", 0};
static const char *const M_BADownload[] = {0};
cx_class_t BADownloadManager_c __asm__("OBJC_CLASS_$_BADownloadManager"), BADownloadManager_m __asm__("OBJC_METACLASS_$_BADownloadManager");
static const char *const P_BADownloadManager[] = {"w-o:delegate", 0};
static const char *const M_BADownloadManager[] = {0};
cx_class_t BAURLDownload_c __asm__("OBJC_CLASS_$_BAURLDownload"), BAURLDownload_m __asm__("OBJC_METACLASS_$_BAURLDownload");
static const char *const P_BAURLDownload[] = {0};
static const char *const M_BAURLDownload[] = {"-initWithIdentifier:request:fileSize:applicationGroupIdentifier:|ooQo|identifier,request,fileSize,applicationGroupIdentifier", "-initWithIdentifier:request:applicationGroupIdentifier:|ooo|identifier,request,applicationGroupIdentifier", "-initWithIdentifier:request:applicationGroupIdentifier:priority:|oooq|identifier,request,applicationGroupIdentifier,priority", 0};

/* ---------------------------------------------------------------- BrowserEngineKit */
cx_class_t BEAccessibilityTextMarker_c __asm__("OBJC_CLASS_$_BEAccessibilityTextMarker"), BEAccessibilityTextMarker_m __asm__("OBJC_METACLASS_$_BEAccessibilityTextMarker");
static const char *const P_BEAccessibilityTextMarker[] = {0};
static const char *const M_BEAccessibilityTextMarker[] = {0};
cx_class_t BEAccessibilityTextMarkerRange_c __asm__("OBJC_CLASS_$_BEAccessibilityTextMarkerRange"), BEAccessibilityTextMarkerRange_m __asm__("OBJC_METACLASS_$_BEAccessibilityTextMarkerRange");
static const char *const P_BEAccessibilityTextMarkerRange[] = {"w-o:startMarker", "w-o:endMarker", 0};
static const char *const M_BEAccessibilityTextMarkerRange[] = {0};
cx_class_t BEDownloadMonitor_c __asm__("OBJC_CLASS_$_BEDownloadMonitor"), BEDownloadMonitor_m __asm__("OBJC_METACLASS_$_BEDownloadMonitor");
static const char *const P_BEDownloadMonitor[] = {"r-o:identifier", "r-o:sourceURL", "r-o:destinationURL", 0};
static const char *const M_BEDownloadMonitor[] = {"-initWithSourceURL:destinationURL:observedProgress:liveActivityAccessToken:|oooo|sourceURL,destinationURL,observedProgress,liveActivityAccessToken", 0};
cx_class_t BEDownloadMonitorLocation_c __asm__("OBJC_CLASS_$_BEDownloadMonitorLocation"), BEDownloadMonitorLocation_m __asm__("OBJC_METACLASS_$_BEDownloadMonitorLocation");
static const char *const P_BEDownloadMonitorLocation[] = {"r-o:url", "r-o:bookmarkData", 0};
static const char *const M_BEDownloadMonitorLocation[] = {0};
cx_class_t BENetworkingProcess_c __asm__("OBJC_CLASS_$_BENetworkingProcess"), BENetworkingProcess_m __asm__("OBJC_METACLASS_$_BENetworkingProcess");
static const char *const P_BENetworkingProcess[] = {0};
static const char *const M_BENetworkingProcess[] = {0};
cx_class_t BEProcessCapability_c __asm__("OBJC_CLASS_$_BEProcessCapability"), BEProcessCapability_m __asm__("OBJC_METACLASS_$_BEProcessCapability");
static const char *const P_BEProcessCapability[] = {0};
static const char *const M_BEProcessCapability[] = {"+mediaPlaybackAndCaptureWithEnvironment:|o|environment", "+screenCaptureWithEnvironment:|o|environment", "+background||", "+foreground||", "+suspended||", 0};
cx_class_t BERenderingProcess_c __asm__("OBJC_CLASS_$_BERenderingProcess"), BERenderingProcess_m __asm__("OBJC_METACLASS_$_BERenderingProcess");
static const char *const P_BERenderingProcess[] = {0};
static const char *const M_BERenderingProcess[] = {0};
cx_class_t BETextAlternatives_c __asm__("OBJC_CLASS_$_BETextAlternatives"), BETextAlternatives_m __asm__("OBJC_METACLASS_$_BETextAlternatives");
static const char *const P_BETextAlternatives[] = {"r-o:primaryString", "r-o:alternativeStrings", 0};
static const char *const M_BETextAlternatives[] = {0};
cx_class_t BETextSuggestion_c __asm__("OBJC_CLASS_$_BETextSuggestion"), BETextSuggestion_m __asm__("OBJC_METACLASS_$_BETextSuggestion");
static const char *const P_BETextSuggestion[] = {"rco:inputText", 0};
static const char *const M_BETextSuggestion[] = {"-initWithInputText:|o|inputText", 0};
cx_class_t BEWebAppManifest_c __asm__("OBJC_CLASS_$_BEWebAppManifest"), BEWebAppManifest_m __asm__("OBJC_METACLASS_$_BEWebAppManifest");
static const char *const P_BEWebAppManifest[] = {"rco:jsonData", "rco:manifestURL", 0};
static const char *const M_BEWebAppManifest[] = {"-initWithJSONData:manifestURL:|oo|jsonData,manifestURL", 0};
cx_class_t BEWebContentProcess_c __asm__("OBJC_CLASS_$_BEWebContentProcess"), BEWebContentProcess_m __asm__("OBJC_METACLASS_$_BEWebContentProcess");
static const char *const P_BEWebContentProcess[] = {0};
static const char *const M_BEWebContentProcess[] = {0};

/* ---------------------------------------------------------------- CallKit */
cx_class_t CXAction_c __asm__("OBJC_CLASS_$_CXAction"), CXAction_m __asm__("OBJC_METACLASS_$_CXAction");
static const char *const P_CXAction[] = {"rco:UUID", "r-B:complete:isComplete", "r-o:timeoutDate", 0};
static const char *const M_CXAction[] = {0};
cx_class_t CXCallAction_c __asm__("OBJC_CLASS_$_CXCallAction"), CXCallAction_m __asm__("OBJC_METACLASS_$_CXCallAction");
static const char *const P_CXCallAction[] = {"rco:callUUID", 0};
static const char *const M_CXCallAction[] = {"-initWithCallUUID:|o|callUUID", 0};
cx_class_t CXCallDirectoryExtensionContext_c __asm__("OBJC_CLASS_$_CXCallDirectoryExtensionContext"), CXCallDirectoryExtensionContext_m __asm__("OBJC_METACLASS_$_CXCallDirectoryExtensionContext");
static const char *const P_CXCallDirectoryExtensionContext[] = {"w-o:delegate", "r-B:incremental:isIncremental", 0};
static const char *const M_CXCallDirectoryExtensionContext[] = {0};
cx_class_t CXCallDirectoryManager_c __asm__("OBJC_CLASS_$_CXCallDirectoryManager"), CXCallDirectoryManager_m __asm__("OBJC_METACLASS_$_CXCallDirectoryManager");
static const char *const P_CXCallDirectoryManager[] = {0};
static const char *const M_CXCallDirectoryManager[] = {0};
cx_class_t CXCallDirectoryProvider_c __asm__("OBJC_CLASS_$_CXCallDirectoryProvider"), CXCallDirectoryProvider_m __asm__("OBJC_METACLASS_$_CXCallDirectoryProvider");
static const char *const P_CXCallDirectoryProvider[] = {0};
static const char *const M_CXCallDirectoryProvider[] = {0};
cx_class_t CXPlayDTMFCallAction_c __asm__("OBJC_CLASS_$_CXPlayDTMFCallAction"), CXPlayDTMFCallAction_m __asm__("OBJC_METACLASS_$_CXPlayDTMFCallAction");
static const char *const P_CXPlayDTMFCallAction[] = {"wco:digits", "w-q:type", 0};
static const char *const M_CXPlayDTMFCallAction[] = {"-initWithCallUUID:digits:type:|ooq|callUUID,digits,type", "-initWithCallUUID:|o|callUUID", 0};
cx_class_t CXSetGroupCallAction_c __asm__("OBJC_CLASS_$_CXSetGroupCallAction"), CXSetGroupCallAction_m __asm__("OBJC_METACLASS_$_CXSetGroupCallAction");
static const char *const P_CXSetGroupCallAction[] = {"wco:callUUIDToGroupWith", 0};
static const char *const M_CXSetGroupCallAction[] = {"-initWithCallUUID:callUUIDToGroupWith:|oo|callUUID,callUUIDToGroupWith", "-initWithCallUUID:|o|callUUID", 0};

/* ---------------------------------------------------------------- Cinematic */
cx_class_t CNAssetInfo_c __asm__("OBJC_CLASS_$_CNAssetInfo"), CNAssetInfo_m __asm__("OBJC_METACLASS_$_CNAssetInfo");
static const char *const P_CNAssetInfo[] = {"r-o:asset", "r-o:allCinematicTracks", "r-o:cinematicVideoTrack", "r-o:cinematicDisparityTrack", "r-o:cinematicMetadataTrack", "r-P:naturalSize", "r-P:preferredSize", "r-o:frameTimingTrack", "r-o:videoCompositionTracks", "r-o:videoCompositionTrackIDs", "r-o:sampleDataTrackIDs", "r-B:preprocessed:isPreprocessed", "r-q:cinematicCapability", "r-q:resourceStatus", 0};
static const char *const M_CNAssetInfo[] = {0};
cx_class_t CNAssetPreprocessConfiguration_c __asm__("OBJC_CLASS_$_CNAssetPreprocessConfiguration"), CNAssetPreprocessConfiguration_m __asm__("OBJC_METACLASS_$_CNAssetPreprocessConfiguration");
static const char *const P_CNAssetPreprocessConfiguration[] = {"w-B:referenceSourceAssetTracks", "r-o:destinationAssetURL", 0};
static const char *const M_CNAssetPreprocessConfiguration[] = {"-initWithDestinationAssetURL:|o|destinationAssetURL", 0};
cx_class_t CNAssetSpatialAudioInfo_c __asm__("OBJC_CLASS_$_CNAssetSpatialAudioInfo"), CNAssetSpatialAudioInfo_m __asm__("OBJC_METACLASS_$_CNAssetSpatialAudioInfo");
static const char *const P_CNAssetSpatialAudioInfo[] = {"r-o:defaultSpatialAudioTrack", "r-f:defaultEffectIntensity", "r-q:defaultRenderingStyle", "r-o:spatialAudioMixMetadata", 0};
static const char *const M_CNAssetSpatialAudioInfo[] = {0};
cx_class_t CNBoundsPrediction_c __asm__("OBJC_CLASS_$_CNBoundsPrediction"), CNBoundsPrediction_m __asm__("OBJC_METACLASS_$_CNBoundsPrediction");
static const char *const P_CNBoundsPrediction[] = {"w-4:normalizedBounds", "w-f:confidence", 0};
static const char *const M_CNBoundsPrediction[] = {0};
cx_class_t CNCompositionInfo_c __asm__("OBJC_CLASS_$_CNCompositionInfo"), CNCompositionInfo_m __asm__("OBJC_METACLASS_$_CNCompositionInfo");
static const char *const P_CNCompositionInfo[] = {0};
static const char *const M_CNCompositionInfo[] = {0};
cx_class_t CNDetectionTrack_c __asm__("OBJC_CLASS_$_CNDetectionTrack"), CNDetectionTrack_m __asm__("OBJC_METACLASS_$_CNDetectionTrack");
static const char *const P_CNDetectionTrack[] = {"r-q:detectionType", "r-q:detectionID", "r-q:detectionGroupID", "r-B:userCreated:isUserCreated", "r-B:discrete:isDiscrete", 0};
static const char *const M_CNDetectionTrack[] = {0};
cx_class_t CNCustomDetectionTrack_c __asm__("OBJC_CLASS_$_CNCustomDetectionTrack"), CNCustomDetectionTrack_m __asm__("OBJC_METACLASS_$_CNCustomDetectionTrack");
static const char *const P_CNCustomDetectionTrack[] = {"r-o:allDetections", 0};
static const char *const M_CNCustomDetectionTrack[] = {"-initWithDetections:smooth:|oB|detections,applySmoothing", 0};
cx_class_t CNDecision_c __asm__("OBJC_CLASS_$_CNDecision"), CNDecision_m __asm__("OBJC_METACLASS_$_CNDecision");
static const char *const P_CNDecision[] = {"r-q:detectionID", "r-q:detectionGroupID", "r-B:userDecision:isUserDecision", "r-B:groupDecision:isGroupDecision", "r-B:strongDecision:isStrongDecision", 0};
static const char *const M_CNDecision[] = {0};
cx_class_t CNDetection_c __asm__("OBJC_CLASS_$_CNDetection"), CNDetection_m __asm__("OBJC_METACLASS_$_CNDetection");
static const char *const P_CNDetection[] = {"r-q:detectionType", "r-4:normalizedRect", "r-f:focusDisparity", "r-q:detectionID", "r-q:detectionGroupID", 0};
static const char *const M_CNDetection[] = {0};
cx_class_t CNFixedDetectionTrack_c __asm__("OBJC_CLASS_$_CNFixedDetectionTrack"), CNFixedDetectionTrack_m __asm__("OBJC_METACLASS_$_CNFixedDetectionTrack");
static const char *const P_CNFixedDetectionTrack[] = {"r-f:focusDisparity", "r-o:originalDetection", 0};
static const char *const M_CNFixedDetectionTrack[] = {"-initWithFocusDisparity:|f|focusDisparity", "-initWithOriginalDetection:|o|originalDetection", 0};
cx_class_t CNImageRenderingSession_c __asm__("OBJC_CLASS_$_CNImageRenderingSession"), CNImageRenderingSession_m __asm__("OBJC_METACLASS_$_CNImageRenderingSession");
static const char *const P_CNImageRenderingSession[] = {"r-o:configuration", 0};
static const char *const M_CNImageRenderingSession[] = {"-initWithConfiguration:|o|configuration", 0};
cx_class_t CNImageRenderingSessionConfiguration_c __asm__("OBJC_CLASS_$_CNImageRenderingSessionConfiguration"), CNImageRenderingSessionConfiguration_m __asm__("OBJC_METACLASS_$_CNImageRenderingSessionConfiguration");
static const char *const P_CNImageRenderingSessionConfiguration[] = {"r-q:quality", "r-q:renderingVersion", 0};
static const char *const M_CNImageRenderingSessionConfiguration[] = {"-initWithQuality:|q|quality", "-initWithQuality:renderingVersion:|qq|quality,renderingVersion", 0};
cx_class_t CNObjectTracker_c __asm__("OBJC_CLASS_$_CNObjectTracker"), CNObjectTracker_m __asm__("OBJC_METACLASS_$_CNObjectTracker");
static const char *const P_CNObjectTracker[] = {0};
static const char *const M_CNObjectTracker[] = {"-initWithCommandQueue:|o|commandQueue", 0};
cx_class_t CNRenderingSession_c __asm__("OBJC_CLASS_$_CNRenderingSession"), CNRenderingSession_m __asm__("OBJC_METACLASS_$_CNRenderingSession");
static const char *const P_CNRenderingSession[] = {"r-o:commandQueue", "r-o:sessionAttributes", "r-q:quality", 0};
static const char *const M_CNRenderingSession[] = {0};
cx_class_t CNRenderingSessionAttributes_c __asm__("OBJC_CLASS_$_CNRenderingSessionAttributes"), CNRenderingSessionAttributes_m __asm__("OBJC_METACLASS_$_CNRenderingSessionAttributes");
static const char *const P_CNRenderingSessionAttributes[] = {"r-q:renderingVersion", 0};
static const char *const M_CNRenderingSessionAttributes[] = {0};
cx_class_t CNRenderingSessionFrameAttributes_c __asm__("OBJC_CLASS_$_CNRenderingSessionFrameAttributes"), CNRenderingSessionFrameAttributes_m __asm__("OBJC_METACLASS_$_CNRenderingSessionFrameAttributes");
static const char *const P_CNRenderingSessionFrameAttributes[] = {"w-f:focusDisparity", "w-f:fNumber", 0};
static const char *const M_CNRenderingSessionFrameAttributes[] = {"-initWithTimedMetadataGroup:sessionAttributes:|oo|metadataGroup,sessionAttributes", 0};
cx_class_t CNScript_c __asm__("OBJC_CLASS_$_CNScript"), CNScript_m __asm__("OBJC_METACLASS_$_CNScript");
static const char *const P_CNScript[] = {"w-f:fNumber", "r-o:addedDetectionTracks", 0};
static const char *const M_CNScript[] = {0};
cx_class_t CNScriptChanges_c __asm__("OBJC_CLASS_$_CNScriptChanges"), CNScriptChanges_m __asm__("OBJC_METACLASS_$_CNScriptChanges");
static const char *const P_CNScriptChanges[] = {"r-o:dataRepresentation", "r-f:fNumber", "r-o:userDecisions", "r-o:addedDetectionTracks", 0};
static const char *const M_CNScriptChanges[] = {"-initWithDataRepresentation:|o|dataRepresentation", 0};
cx_class_t CNScriptFrame_c __asm__("OBJC_CLASS_$_CNScriptFrame"), CNScriptFrame_m __asm__("OBJC_METACLASS_$_CNScriptFrame");
static const char *const P_CNScriptFrame[] = {"r-f:focusDisparity", "r-o:focusDetection", "r-o:allDetections", 0};
static const char *const M_CNScriptFrame[] = {0};

/* ---------------------------------------------------------------- CloudKit */
cx_class_t CKAllowedSharingOptions_c __asm__("OBJC_CLASS_$_CKAllowedSharingOptions"), CKAllowedSharingOptions_m __asm__("OBJC_METACLASS_$_CKAllowedSharingOptions");
static const char *const P_CKAllowedSharingOptions[] = {"w-Q:allowedParticipantPermissionOptions", "w-Q:allowedParticipantAccessOptions", "w-B:allowsParticipantsToInviteOthers", "w-B:allowsAccessRequests", 0};
static const char *const M_CKAllowedSharingOptions[] = {"-initWithAllowedParticipantPermissionOptions:allowedParticipantAccessOptions:|QQ|allowedParticipantPermissionOptions,allowedParticipantAccessOptions", 0};
cx_class_t CKDatabaseNotification_c __asm__("OBJC_CLASS_$_CKDatabaseNotification"), CKDatabaseNotification_m __asm__("OBJC_METACLASS_$_CKDatabaseNotification");
static const char *const P_CKDatabaseNotification[] = {"r-q:databaseScope", 0};
static const char *const M_CKDatabaseNotification[] = {0};
cx_class_t CKFetchNotificationChangesOperation_c __asm__("OBJC_CLASS_$_CKFetchNotificationChangesOperation"), CKFetchNotificationChangesOperation_m __asm__("OBJC_METACLASS_$_CKFetchNotificationChangesOperation");
static const char *const P_CKFetchNotificationChangesOperation[] = {0};
static const char *const M_CKFetchNotificationChangesOperation[] = {0};
cx_class_t CKFetchRecordZoneChangesOptions_c __asm__("OBJC_CLASS_$_CKFetchRecordZoneChangesOptions"), CKFetchRecordZoneChangesOptions_m __asm__("OBJC_METACLASS_$_CKFetchRecordZoneChangesOptions");
static const char *const P_CKFetchRecordZoneChangesOptions[] = {"wco:previousServerChangeToken", "w-Q:resultsLimit", "wco:desiredKeys", 0};
static const char *const M_CKFetchRecordZoneChangesOptions[] = {0};
cx_class_t CKLocationSortDescriptor_c __asm__("OBJC_CLASS_$_CKLocationSortDescriptor"), CKLocationSortDescriptor_m __asm__("OBJC_METACLASS_$_CKLocationSortDescriptor");
static const char *const P_CKLocationSortDescriptor[] = {"rco:relativeLocation", 0};
static const char *const M_CKLocationSortDescriptor[] = {"-initWithKey:relativeLocation:|oo|key,relativeLocation", 0};
cx_class_t CKMarkNotificationsReadOperation_c __asm__("OBJC_CLASS_$_CKMarkNotificationsReadOperation"), CKMarkNotificationsReadOperation_m __asm__("OBJC_METACLASS_$_CKMarkNotificationsReadOperation");
static const char *const P_CKMarkNotificationsReadOperation[] = {0};
static const char *const M_CKMarkNotificationsReadOperation[] = {0};
cx_class_t CKModifyBadgeOperation_c __asm__("OBJC_CLASS_$_CKModifyBadgeOperation"), CKModifyBadgeOperation_m __asm__("OBJC_METACLASS_$_CKModifyBadgeOperation");
static const char *const P_CKModifyBadgeOperation[] = {0};
static const char *const M_CKModifyBadgeOperation[] = {0};
cx_class_t CKNotificationID_c __asm__("OBJC_CLASS_$_CKNotificationID"), CKNotificationID_m __asm__("OBJC_METACLASS_$_CKNotificationID");
static const char *const P_CKNotificationID[] = {0};
static const char *const M_CKNotificationID[] = {0};
cx_class_t CKQueryNotification_c __asm__("OBJC_CLASS_$_CKQueryNotification"), CKQueryNotification_m __asm__("OBJC_METACLASS_$_CKQueryNotification");
static const char *const P_CKQueryNotification[] = {"r-q:queryNotificationReason", "rco:recordFields", "rco:recordID", "r-q:databaseScope", 0};
static const char *const M_CKQueryNotification[] = {0};
cx_class_t CKRecordZoneNotification_c __asm__("OBJC_CLASS_$_CKRecordZoneNotification"), CKRecordZoneNotification_m __asm__("OBJC_METACLASS_$_CKRecordZoneNotification");
static const char *const P_CKRecordZoneNotification[] = {"rco:recordZoneID", "r-q:databaseScope", 0};
static const char *const M_CKRecordZoneNotification[] = {0};
cx_class_t CKShareAccessRequester_c __asm__("OBJC_CLASS_$_CKShareAccessRequester"), CKShareAccessRequester_m __asm__("OBJC_METACLASS_$_CKShareAccessRequester");
static const char *const P_CKShareAccessRequester[] = {"rco:userIdentity", "rco:participantLookupInfo", "rco:contact", 0};
static const char *const M_CKShareAccessRequester[] = {0};
cx_class_t CKShareBlockedIdentity_c __asm__("OBJC_CLASS_$_CKShareBlockedIdentity"), CKShareBlockedIdentity_m __asm__("OBJC_METACLASS_$_CKShareBlockedIdentity");
static const char *const P_CKShareBlockedIdentity[] = {"rco:userIdentity", "rco:contact", 0};
static const char *const M_CKShareBlockedIdentity[] = {0};
cx_class_t CKShareRequestAccessOperation_c __asm__("OBJC_CLASS_$_CKShareRequestAccessOperation"), CKShareRequestAccessOperation_m __asm__("OBJC_METACLASS_$_CKShareRequestAccessOperation");
static const char *const P_CKShareRequestAccessOperation[] = {"wco:shareURLs", "w-k:perShareAccessRequestCompletionBlock", "w-k:shareRequestAccessCompletionBlock", 0};
static const char *const M_CKShareRequestAccessOperation[] = {"-initWithShareURLs:|o|shareURLs", 0};
cx_class_t CKSyncEngine_c __asm__("OBJC_CLASS_$_CKSyncEngine"), CKSyncEngine_m __asm__("OBJC_METACLASS_$_CKSyncEngine");
static const char *const P_CKSyncEngine[] = {"r-o:database", "r-o:state", 0};
static const char *const M_CKSyncEngine[] = {"-initWithConfiguration:|o|configuration", 0};
cx_class_t CKSyncEngineEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineEvent"), CKSyncEngineEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineEvent");
static const char *const P_CKSyncEngineEvent[] = {"r-q:type", "r-o:stateUpdateEvent", "r-o:accountChangeEvent", "r-o:willFetchChangesEvent", "r-o:fetchedDatabaseChangesEvent", "r-o:didFetchChangesEvent", "r-o:willFetchRecordZoneChangesEvent", "r-o:fetchedRecordZoneChangesEvent", "r-o:didFetchRecordZoneChangesEvent", "r-o:willSendChangesEvent", "r-o:sentDatabaseChangesEvent", "r-o:sentRecordZoneChangesEvent", "r-o:didSendChangesEvent", 0};
static const char *const M_CKSyncEngineEvent[] = {0};
cx_class_t CKSyncEngineAccountChangeEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineAccountChangeEvent"), CKSyncEngineAccountChangeEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineAccountChangeEvent");
static const char *const P_CKSyncEngineAccountChangeEvent[] = {"r-q:changeType", "rco:previousUser", "rco:currentUser", 0};
static const char *const M_CKSyncEngineAccountChangeEvent[] = {0};
cx_class_t CKSyncEngineConfiguration_c __asm__("OBJC_CLASS_$_CKSyncEngineConfiguration"), CKSyncEngineConfiguration_m __asm__("OBJC_METACLASS_$_CKSyncEngineConfiguration");
static const char *const P_CKSyncEngineConfiguration[] = {"w-o:database", "wco:stateSerialization", "w-o:delegate", "w-B:automaticallySync", "wco:subscriptionID", 0};
static const char *const M_CKSyncEngineConfiguration[] = {"-initWithDatabase:stateSerialization:delegate:|ooo|database,stateSerialization,delegate", 0};
cx_class_t CKSyncEngineDidFetchChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineDidFetchChangesEvent"), CKSyncEngineDidFetchChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineDidFetchChangesEvent");
static const char *const P_CKSyncEngineDidFetchChangesEvent[] = {"r-o:context", 0};
static const char *const M_CKSyncEngineDidFetchChangesEvent[] = {0};
cx_class_t CKSyncEngineDidFetchRecordZoneChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineDidFetchRecordZoneChangesEvent"), CKSyncEngineDidFetchRecordZoneChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineDidFetchRecordZoneChangesEvent");
static const char *const P_CKSyncEngineDidFetchRecordZoneChangesEvent[] = {"rco:zoneID", "rco:error", 0};
static const char *const M_CKSyncEngineDidFetchRecordZoneChangesEvent[] = {0};
cx_class_t CKSyncEngineDidSendChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineDidSendChangesEvent"), CKSyncEngineDidSendChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineDidSendChangesEvent");
static const char *const P_CKSyncEngineDidSendChangesEvent[] = {"r-o:context", 0};
static const char *const M_CKSyncEngineDidSendChangesEvent[] = {0};
cx_class_t CKSyncEngineFailedRecordSave_c __asm__("OBJC_CLASS_$_CKSyncEngineFailedRecordSave"), CKSyncEngineFailedRecordSave_m __asm__("OBJC_METACLASS_$_CKSyncEngineFailedRecordSave");
static const char *const P_CKSyncEngineFailedRecordSave[] = {"r-o:record", "r-o:error", 0};
static const char *const M_CKSyncEngineFailedRecordSave[] = {0};
cx_class_t CKSyncEngineFailedZoneSave_c __asm__("OBJC_CLASS_$_CKSyncEngineFailedZoneSave"), CKSyncEngineFailedZoneSave_m __asm__("OBJC_METACLASS_$_CKSyncEngineFailedZoneSave");
static const char *const P_CKSyncEngineFailedZoneSave[] = {"r-o:recordZone", "r-o:error", 0};
static const char *const M_CKSyncEngineFailedZoneSave[] = {0};
cx_class_t CKSyncEngineFetchChangesContext_c __asm__("OBJC_CLASS_$_CKSyncEngineFetchChangesContext"), CKSyncEngineFetchChangesContext_m __asm__("OBJC_METACLASS_$_CKSyncEngineFetchChangesContext");
static const char *const P_CKSyncEngineFetchChangesContext[] = {"r-q:reason", "rco:options", 0};
static const char *const M_CKSyncEngineFetchChangesContext[] = {0};
cx_class_t CKSyncEngineFetchChangesOptions_c __asm__("OBJC_CLASS_$_CKSyncEngineFetchChangesOptions"), CKSyncEngineFetchChangesOptions_m __asm__("OBJC_METACLASS_$_CKSyncEngineFetchChangesOptions");
static const char *const P_CKSyncEngineFetchChangesOptions[] = {"wco:scope", "w-o:operationGroup", "wco:prioritizedZoneIDs", 0};
static const char *const M_CKSyncEngineFetchChangesOptions[] = {"-initWithScope:|o|scope", 0};
cx_class_t CKSyncEngineFetchChangesScope_c __asm__("OBJC_CLASS_$_CKSyncEngineFetchChangesScope"), CKSyncEngineFetchChangesScope_m __asm__("OBJC_METACLASS_$_CKSyncEngineFetchChangesScope");
static const char *const P_CKSyncEngineFetchChangesScope[] = {"rco:zoneIDs", "rco:excludedZoneIDs", 0};
static const char *const M_CKSyncEngineFetchChangesScope[] = {"-initWithZoneIDs:|o|zoneIDs", "-initWithExcludedZoneIDs:|o|zoneIDs", 0};
cx_class_t CKSyncEngineFetchedDatabaseChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineFetchedDatabaseChangesEvent"), CKSyncEngineFetchedDatabaseChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineFetchedDatabaseChangesEvent");
static const char *const P_CKSyncEngineFetchedDatabaseChangesEvent[] = {"rco:modifications", "rco:deletions", 0};
static const char *const M_CKSyncEngineFetchedDatabaseChangesEvent[] = {0};
cx_class_t CKSyncEngineFetchedRecordDeletion_c __asm__("OBJC_CLASS_$_CKSyncEngineFetchedRecordDeletion"), CKSyncEngineFetchedRecordDeletion_m __asm__("OBJC_METACLASS_$_CKSyncEngineFetchedRecordDeletion");
static const char *const P_CKSyncEngineFetchedRecordDeletion[] = {"rco:recordID", "rco:recordType", 0};
static const char *const M_CKSyncEngineFetchedRecordDeletion[] = {0};
cx_class_t CKSyncEngineFetchedRecordZoneChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineFetchedRecordZoneChangesEvent"), CKSyncEngineFetchedRecordZoneChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineFetchedRecordZoneChangesEvent");
static const char *const P_CKSyncEngineFetchedRecordZoneChangesEvent[] = {"rco:modifications", "rco:deletions", 0};
static const char *const M_CKSyncEngineFetchedRecordZoneChangesEvent[] = {0};
cx_class_t CKSyncEngineFetchedZoneDeletion_c __asm__("OBJC_CLASS_$_CKSyncEngineFetchedZoneDeletion"), CKSyncEngineFetchedZoneDeletion_m __asm__("OBJC_METACLASS_$_CKSyncEngineFetchedZoneDeletion");
static const char *const P_CKSyncEngineFetchedZoneDeletion[] = {"rco:zoneID", "r-q:reason", 0};
static const char *const M_CKSyncEngineFetchedZoneDeletion[] = {0};
cx_class_t CKSyncEnginePendingDatabaseChange_c __asm__("OBJC_CLASS_$_CKSyncEnginePendingDatabaseChange"), CKSyncEnginePendingDatabaseChange_m __asm__("OBJC_METACLASS_$_CKSyncEnginePendingDatabaseChange");
static const char *const P_CKSyncEnginePendingDatabaseChange[] = {"rco:zoneID", "r-q:type", 0};
static const char *const M_CKSyncEnginePendingDatabaseChange[] = {0};
cx_class_t CKSyncEnginePendingRecordZoneChange_c __asm__("OBJC_CLASS_$_CKSyncEnginePendingRecordZoneChange"), CKSyncEnginePendingRecordZoneChange_m __asm__("OBJC_METACLASS_$_CKSyncEnginePendingRecordZoneChange");
static const char *const P_CKSyncEnginePendingRecordZoneChange[] = {"rco:recordID", "r-q:type", 0};
static const char *const M_CKSyncEnginePendingRecordZoneChange[] = {"-initWithRecordID:type:|oq|recordID,type", 0};
cx_class_t CKSyncEnginePendingZoneDelete_c __asm__("OBJC_CLASS_$_CKSyncEnginePendingZoneDelete"), CKSyncEnginePendingZoneDelete_m __asm__("OBJC_METACLASS_$_CKSyncEnginePendingZoneDelete");
static const char *const P_CKSyncEnginePendingZoneDelete[] = {0};
static const char *const M_CKSyncEnginePendingZoneDelete[] = {"-initWithZoneID:|o|zoneID", 0};
cx_class_t CKSyncEnginePendingZoneSave_c __asm__("OBJC_CLASS_$_CKSyncEnginePendingZoneSave"), CKSyncEnginePendingZoneSave_m __asm__("OBJC_METACLASS_$_CKSyncEnginePendingZoneSave");
static const char *const P_CKSyncEnginePendingZoneSave[] = {"rco:zone", 0};
static const char *const M_CKSyncEnginePendingZoneSave[] = {"-initWithZone:|o|zone", 0};
cx_class_t CKSyncEngineRecordZoneChangeBatch_c __asm__("OBJC_CLASS_$_CKSyncEngineRecordZoneChangeBatch"), CKSyncEngineRecordZoneChangeBatch_m __asm__("OBJC_METACLASS_$_CKSyncEngineRecordZoneChangeBatch");
static const char *const P_CKSyncEngineRecordZoneChangeBatch[] = {"rco:recordsToSave", "rco:recordIDsToDelete", "w-B:atomicByZone", 0};
static const char *const M_CKSyncEngineRecordZoneChangeBatch[] = {"-initWithPendingChanges:recordProvider:|ok|pendingChanges,recordProvider", "-initWithRecordsToSave:recordIDsToDelete:atomicByZone:|ooB|recordsToSave,recordIDsToDelete,atomicByZone", 0};
cx_class_t CKSyncEngineSendChangesContext_c __asm__("OBJC_CLASS_$_CKSyncEngineSendChangesContext"), CKSyncEngineSendChangesContext_m __asm__("OBJC_METACLASS_$_CKSyncEngineSendChangesContext");
static const char *const P_CKSyncEngineSendChangesContext[] = {"r-q:reason", "rco:options", 0};
static const char *const M_CKSyncEngineSendChangesContext[] = {0};
cx_class_t CKSyncEngineSendChangesOptions_c __asm__("OBJC_CLASS_$_CKSyncEngineSendChangesOptions"), CKSyncEngineSendChangesOptions_m __asm__("OBJC_METACLASS_$_CKSyncEngineSendChangesOptions");
static const char *const P_CKSyncEngineSendChangesOptions[] = {"wco:scope", "w-o:operationGroup", 0};
static const char *const M_CKSyncEngineSendChangesOptions[] = {"-initWithScope:|o|scope", 0};
cx_class_t CKSyncEngineSendChangesScope_c __asm__("OBJC_CLASS_$_CKSyncEngineSendChangesScope"), CKSyncEngineSendChangesScope_m __asm__("OBJC_METACLASS_$_CKSyncEngineSendChangesScope");
static const char *const P_CKSyncEngineSendChangesScope[] = {"rco:zoneIDs", "rco:excludedZoneIDs", "rco:recordIDs", 0};
static const char *const M_CKSyncEngineSendChangesScope[] = {"-initWithZoneIDs:|o|zoneIDs", "-initWithExcludedZoneIDs:|o|excludedZoneIDs", "-initWithRecordIDs:|o|recordIDs", 0};
cx_class_t CKSyncEngineSentDatabaseChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineSentDatabaseChangesEvent"), CKSyncEngineSentDatabaseChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineSentDatabaseChangesEvent");
static const char *const P_CKSyncEngineSentDatabaseChangesEvent[] = {"rco:savedZones", "rco:failedZoneSaves", "rco:deletedZoneIDs", "rco:failedZoneDeletes", 0};
static const char *const M_CKSyncEngineSentDatabaseChangesEvent[] = {0};
cx_class_t CKSyncEngineSentRecordZoneChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineSentRecordZoneChangesEvent"), CKSyncEngineSentRecordZoneChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineSentRecordZoneChangesEvent");
static const char *const P_CKSyncEngineSentRecordZoneChangesEvent[] = {"rco:savedRecords", "rco:failedRecordSaves", "rco:deletedRecordIDs", "rco:failedRecordDeletes", 0};
static const char *const M_CKSyncEngineSentRecordZoneChangesEvent[] = {0};
cx_class_t CKSyncEngineState_c __asm__("OBJC_CLASS_$_CKSyncEngineState"), CKSyncEngineState_m __asm__("OBJC_METACLASS_$_CKSyncEngineState");
static const char *const P_CKSyncEngineState[] = {"rco:pendingRecordZoneChanges", "rco:pendingDatabaseChanges", "w-B:hasPendingUntrackedChanges", "rco:zoneIDsWithUnfetchedServerChanges", 0};
static const char *const M_CKSyncEngineState[] = {0};
cx_class_t CKSyncEngineStateSerialization_c __asm__("OBJC_CLASS_$_CKSyncEngineStateSerialization"), CKSyncEngineStateSerialization_m __asm__("OBJC_METACLASS_$_CKSyncEngineStateSerialization");
static const char *const P_CKSyncEngineStateSerialization[] = {0};
static const char *const M_CKSyncEngineStateSerialization[] = {0};
cx_class_t CKSyncEngineStateUpdateEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineStateUpdateEvent"), CKSyncEngineStateUpdateEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineStateUpdateEvent");
static const char *const P_CKSyncEngineStateUpdateEvent[] = {"rco:stateSerialization", 0};
static const char *const M_CKSyncEngineStateUpdateEvent[] = {0};
cx_class_t CKSyncEngineWillFetchChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineWillFetchChangesEvent"), CKSyncEngineWillFetchChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineWillFetchChangesEvent");
static const char *const P_CKSyncEngineWillFetchChangesEvent[] = {"r-o:context", 0};
static const char *const M_CKSyncEngineWillFetchChangesEvent[] = {0};
cx_class_t CKSyncEngineWillFetchRecordZoneChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineWillFetchRecordZoneChangesEvent"), CKSyncEngineWillFetchRecordZoneChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineWillFetchRecordZoneChangesEvent");
static const char *const P_CKSyncEngineWillFetchRecordZoneChangesEvent[] = {"rco:zoneID", 0};
static const char *const M_CKSyncEngineWillFetchRecordZoneChangesEvent[] = {0};
cx_class_t CKSyncEngineWillSendChangesEvent_c __asm__("OBJC_CLASS_$_CKSyncEngineWillSendChangesEvent"), CKSyncEngineWillSendChangesEvent_m __asm__("OBJC_METACLASS_$_CKSyncEngineWillSendChangesEvent");
static const char *const P_CKSyncEngineWillSendChangesEvent[] = {"r-o:context", 0};
static const char *const M_CKSyncEngineWillSendChangesEvent[] = {0};
cx_class_t CKSystemSharingUIObserver_c __asm__("OBJC_CLASS_$_CKSystemSharingUIObserver"), CKSystemSharingUIObserver_m __asm__("OBJC_METACLASS_$_CKSystemSharingUIObserver");
static const char *const P_CKSystemSharingUIObserver[] = {"w-k:systemSharingUIDidSaveShareBlock", "w-k:systemSharingUIDidStopSharingBlock", 0};
static const char *const M_CKSystemSharingUIObserver[] = {"-initWithContainer:|o|container", 0};

/* ---------------------------------------------------------------- Collaboration */
cx_class_t CBIdentityPicker_c __asm__("OBJC_CLASS_$_CBIdentityPicker"), CBIdentityPicker_m __asm__("OBJC_METACLASS_$_CBIdentityPicker");
static const char *const P_CBIdentityPicker[] = {"wco:title", "w-B:allowsMultipleSelection", "r-o:identities", 0};
static const char *const M_CBIdentityPicker[] = {0};

/* ---------------------------------------------------------------- CoreBluetooth */
cx_class_t CBL2CAPChannel_c __asm__("OBJC_CLASS_$_CBL2CAPChannel"), CBL2CAPChannel_m __asm__("OBJC_METACLASS_$_CBL2CAPChannel");
static const char *const P_CBL2CAPChannel[] = {"r-o:peer", "r-o:inputStream", "r-o:outputStream", "r-S:PSM", 0};
static const char *const M_CBL2CAPChannel[] = {0};

/* ---------------------------------------------------------------- CoreImage */
cx_class_t CIBarcodeDescriptor_c __asm__("OBJC_CLASS_$_CIBarcodeDescriptor"), CIBarcodeDescriptor_m __asm__("OBJC_METACLASS_$_CIBarcodeDescriptor");
static const char *const P_CIBarcodeDescriptor[] = {0};
static const char *const M_CIBarcodeDescriptor[] = {0};
cx_class_t CIAztecCodeDescriptor_c __asm__("OBJC_CLASS_$_CIAztecCodeDescriptor"), CIAztecCodeDescriptor_m __asm__("OBJC_METACLASS_$_CIAztecCodeDescriptor");
static const char *const P_CIAztecCodeDescriptor[] = {"r-o:errorCorrectedPayload", "r-B:isCompact", "r-q:layerCount", "r-q:dataCodewordCount", 0};
static const char *const M_CIAztecCodeDescriptor[] = {"-initWithPayload:isCompact:layerCount:dataCodewordCount:|oBqq|errorCorrectedPayload,isCompact,layerCount,dataCodewordCount", "+descriptorWithPayload:isCompact:layerCount:dataCodewordCount:|oBqq|errorCorrectedPayload,isCompact,layerCount,dataCodewordCount", 0};
cx_class_t CIDataMatrixCodeDescriptor_c __asm__("OBJC_CLASS_$_CIDataMatrixCodeDescriptor"), CIDataMatrixCodeDescriptor_m __asm__("OBJC_METACLASS_$_CIDataMatrixCodeDescriptor");
static const char *const P_CIDataMatrixCodeDescriptor[] = {"r-o:errorCorrectedPayload", "r-q:rowCount", "r-q:columnCount", "r-q:eccVersion", 0};
static const char *const M_CIDataMatrixCodeDescriptor[] = {"-initWithPayload:rowCount:columnCount:eccVersion:|oqqq|errorCorrectedPayload,rowCount,columnCount,eccVersion", "+descriptorWithPayload:rowCount:columnCount:eccVersion:|oqqq|errorCorrectedPayload,rowCount,columnCount,eccVersion", 0};
cx_class_t CIFilterGenerator_c __asm__("OBJC_CLASS_$_CIFilterGenerator"), CIFilterGenerator_m __asm__("OBJC_METACLASS_$_CIFilterGenerator");
static const char *const P_CIFilterGenerator[] = {"r-o:exportedKeys", "w-o:classAttributes", 0};
static const char *const M_CIFilterGenerator[] = {"+filterGenerator||", "+filterGeneratorWithContentsOfURL:|o|aURL", "-initWithContentsOfURL:|o|aURL", 0};
cx_class_t CIFilterShape_c __asm__("OBJC_CLASS_$_CIFilterShape"), CIFilterShape_m __asm__("OBJC_METACLASS_$_CIFilterShape");
static const char *const P_CIFilterShape[] = {"r-4:extent", 0};
static const char *const M_CIFilterShape[] = {0};
cx_class_t CIImageAccumulator_c __asm__("OBJC_CLASS_$_CIImageAccumulator"), CIImageAccumulator_m __asm__("OBJC_METACLASS_$_CIImageAccumulator");
static const char *const P_CIImageAccumulator[] = {"r-4:extent", 0};
static const char *const M_CIImageAccumulator[] = {0};
cx_class_t CIPDF417CodeDescriptor_c __asm__("OBJC_CLASS_$_CIPDF417CodeDescriptor"), CIPDF417CodeDescriptor_m __asm__("OBJC_METACLASS_$_CIPDF417CodeDescriptor");
static const char *const P_CIPDF417CodeDescriptor[] = {"r-o:errorCorrectedPayload", "r-B:isCompact", "r-q:rowCount", "r-q:columnCount", 0};
static const char *const M_CIPDF417CodeDescriptor[] = {"-initWithPayload:isCompact:rowCount:columnCount:|oBqq|errorCorrectedPayload,isCompact,rowCount,columnCount", "+descriptorWithPayload:isCompact:rowCount:columnCount:|oBqq|errorCorrectedPayload,isCompact,rowCount,columnCount", 0};
cx_class_t CIPlugIn_c __asm__("OBJC_CLASS_$_CIPlugIn"), CIPlugIn_m __asm__("OBJC_METACLASS_$_CIPlugIn");
static const char *const P_CIPlugIn[] = {0};
static const char *const M_CIPlugIn[] = {0};
cx_class_t CIRAWFilter_c __asm__("OBJC_CLASS_$_CIRAWFilter"), CIRAWFilter_m __asm__("OBJC_METACLASS_$_CIRAWFilter");
static const char *const P_CIRAWFilter[] = {"r-o:supportedDecoderVersions", "r-P:nativeSize", "r-o:properties", "w-B:draftModeEnabled:isDraftModeEnabled", "w-o:decoderVersion", "w-f:scaleFactor", "w-f:exposure", "w-f:baselineExposure", "w-f:shadowBias", "w-f:boostAmount", "w-f:boostShadowAmount", "r-B:highlightRecoverySupported:isHighlightRecoverySupported", "w-B:highlightRecoveryEnabled:isHighlightRecoveryEnabled", "w-B:gamutMappingEnabled:isGamutMappingEnabled", "r-B:lensCorrectionSupported:isLensCorrectionSupported", "w-B:lensCorrectionEnabled:isLensCorrectionEnabled", "r-B:luminanceNoiseReductionSupported:isLuminanceNoiseReductionSupported", "w-f:luminanceNoiseReductionAmount", "r-B:colorNoiseReductionSupported:isColorNoiseReductionSupported", "w-f:colorNoiseReductionAmount", "r-B:sharpnessSupported:isSharpnessSupported", "w-f:sharpnessAmount", "r-B:contrastSupported:isContrastSupported", "w-f:contrastAmount", "r-B:detailSupported:isDetailSupported", "w-f:detailAmount", "r-B:moireReductionSupported:isMoireReductionSupported", "w-f:moireReductionAmount", "r-B:despeckleSupported:isDespeckleSupported", "w-f:despeckleAmount", "r-B:localToneMapSupported:isLocalToneMapSupported", "w-f:localToneMapAmount", "w-f:extendedDynamicRangeAmount", "w-P:neutralChromaticity", "w-P:neutralLocation", "w-f:neutralTemperature", "w-f:neutralTint", "w-o:linearSpaceFilter", "r-o:previewImage", "r-o:portraitEffectsMatte", "r-o:semanticSegmentationSkinMatte", "r-o:semanticSegmentationHairMatte", "r-o:semanticSegmentationGlassesMatte", "r-o:semanticSegmentationSkyMatte", "r-o:semanticSegmentationTeethMatte", 0};
static const char *const M_CIRAWFilter[] = {"+filterWithImageURL:|o|url", "+filterWithImageData:identifierHint:|oo|data,identifierHint", 0};
cx_class_t CIRectangleFeature_c __asm__("OBJC_CLASS_$_CIRectangleFeature"), CIRectangleFeature_m __asm__("OBJC_METACLASS_$_CIRectangleFeature");
static const char *const P_CIRectangleFeature[] = {"r-4:bounds", "r-P:topLeft", "r-P:topRight", "r-P:bottomLeft", "r-P:bottomRight", 0};
static const char *const M_CIRectangleFeature[] = {0};
cx_class_t CIRenderInfo_c __asm__("OBJC_CLASS_$_CIRenderInfo"), CIRenderInfo_m __asm__("OBJC_METACLASS_$_CIRenderInfo");
static const char *const P_CIRenderInfo[] = {"r-d:kernelExecutionTime", "r-d:kernelCompileTime", "r-q:passCount", "r-q:pixelsProcessed", 0};
static const char *const M_CIRenderInfo[] = {0};
cx_class_t CITextFeature_c __asm__("OBJC_CLASS_$_CITextFeature"), CITextFeature_m __asm__("OBJC_METACLASS_$_CITextFeature");
static const char *const P_CITextFeature[] = {"r-4:bounds", "r-P:topLeft", "r-P:topRight", "r-P:bottomLeft", "r-P:bottomRight", "r-o:subFeatures", 0};
static const char *const M_CITextFeature[] = {0};

/* ---------------------------------------------------------------- CoreMIDI */
cx_class_t MIDI2DeviceInfo_c __asm__("OBJC_CLASS_$_MIDI2DeviceInfo"), MIDI2DeviceInfo_m __asm__("OBJC_METACLASS_$_MIDI2DeviceInfo");
static const char *const P_MIDI2DeviceInfo[] = {"r-S:family", "r-S:modelNumber", 0};
static const char *const M_MIDI2DeviceInfo[] = {0};
cx_class_t MIDICIDevice_c __asm__("OBJC_CLASS_$_MIDICIDevice"), MIDICIDevice_m __asm__("OBJC_METACLASS_$_MIDICIDevice");
static const char *const P_MIDICIDevice[] = {"r-o:deviceInfo", "r-I:MUID", "r-B:supportsProtocolNegotiation", "r-B:supportsProfileConfiguration", "r-B:supportsPropertyExchange", "r-B:supportsProcessInquiry", "r-Q:maxSysExSize", "r-Q:maxPropertyExchangeRequests", "r-o:profiles", 0};
static const char *const M_MIDICIDevice[] = {0};
cx_class_t MIDICIDeviceInfo_c __asm__("OBJC_CLASS_$_MIDICIDeviceInfo"), MIDICIDeviceInfo_m __asm__("OBJC_METACLASS_$_MIDICIDeviceInfo");
static const char *const P_MIDICIDeviceInfo[] = {"r-o:manufacturerID", "r-o:family", "r-o:modelNumber", "r-o:revisionLevel", "r-I:midiDestination", 0};
static const char *const M_MIDICIDeviceInfo[] = {0};
cx_class_t MIDICIDeviceManager_c __asm__("OBJC_CLASS_$_MIDICIDeviceManager"), MIDICIDeviceManager_m __asm__("OBJC_METACLASS_$_MIDICIDeviceManager");
static const char *const P_MIDICIDeviceManager[] = {"rco:discoveredCIDevices", 0};
static const char *const M_MIDICIDeviceManager[] = {0};
cx_class_t MIDICIDiscoveredNode_c __asm__("OBJC_CLASS_$_MIDICIDiscoveredNode"), MIDICIDiscoveredNode_m __asm__("OBJC_METACLASS_$_MIDICIDiscoveredNode");
static const char *const P_MIDICIDiscoveredNode[] = {"r-I:destination", "r-o:deviceInfo", "r-B:supportsProfiles", "r-B:supportsProperties", "r-o:maximumSysExSize", 0};
static const char *const M_MIDICIDiscoveredNode[] = {0};
cx_class_t MIDICIDiscoveryManager_c __asm__("OBJC_CLASS_$_MIDICIDiscoveryManager"), MIDICIDiscoveryManager_m __asm__("OBJC_METACLASS_$_MIDICIDiscoveryManager");
static const char *const P_MIDICIDiscoveryManager[] = {0};
static const char *const M_MIDICIDiscoveryManager[] = {"*sharedInstance||", 0};
cx_class_t MIDICIProfile_c __asm__("OBJC_CLASS_$_MIDICIProfile"), MIDICIProfile_m __asm__("OBJC_METACLASS_$_MIDICIProfile");
static const char *const P_MIDICIProfile[] = {"r-o:name", "r-o:profileID", 0};
static const char *const M_MIDICIProfile[] = {"-initWithData:|o|data", "-initWithData:name:|oo|data,inName", 0};
cx_class_t MIDICIProfileState_c __asm__("OBJC_CLASS_$_MIDICIProfileState"), MIDICIProfileState_m __asm__("OBJC_METACLASS_$_MIDICIProfileState");
static const char *const P_MIDICIProfileState[] = {"r-C:midiChannel", "r-o:enabledProfiles", "r-o:disabledProfiles", 0};
static const char *const M_MIDICIProfileState[] = {"-initWithChannel:enabledProfiles:disabledProfiles:|Coo|midiChannelNum,enabled,disabled", "-initWithEnabledProfiles:disabledProfiles:|oo|enabled,disabled", 0};
cx_class_t MIDICIResponder_c __asm__("OBJC_CLASS_$_MIDICIResponder"), MIDICIResponder_m __asm__("OBJC_METACLASS_$_MIDICIResponder");
static const char *const P_MIDICIResponder[] = {"r-o:initiators", "r-o:profileDelegate", "r-o:deviceInfo", 0};
static const char *const M_MIDICIResponder[] = {"-initWithDeviceInfo:profileDelegate:profileStates:supportProperties:|oooB|deviceInfo,delegate,profileList,propertiesSupported", 0};
cx_class_t MIDICISession_c __asm__("OBJC_CLASS_$_MIDICISession"), MIDICISession_m __asm__("OBJC_METACLASS_$_MIDICISession");
static const char *const P_MIDICISession[] = {"r-I:midiDestination", "r-B:supportsProfileCapability", "r-B:supportsPropertyCapability", "r-o:deviceInfo", "r-o:maxSysExSize", "r-o:maxPropertyRequests", "w-k:profileChangedCallback", "w-k:profileSpecificDataHandler", 0};
static const char *const M_MIDICISession[] = {"-initWithDiscoveredNode:dataReadyHandler:disconnectHandler:|okk|discoveredNode,handler,disconnectHandler", 0};
cx_class_t MIDINetworkConnection_c __asm__("OBJC_CLASS_$_MIDINetworkConnection"), MIDINetworkConnection_m __asm__("OBJC_METACLASS_$_MIDINetworkConnection");
static const char *const P_MIDINetworkConnection[] = {"r-o:host", 0};
static const char *const M_MIDINetworkConnection[] = {"+connectionWithHost:|o|host", 0};
cx_class_t MIDINetworkHost_c __asm__("OBJC_CLASS_$_MIDINetworkHost"), MIDINetworkHost_m __asm__("OBJC_METACLASS_$_MIDINetworkHost");
static const char *const P_MIDINetworkHost[] = {"r-o:name", "r-o:address", "r-Q:port", "r-o:netServiceName", "r-o:netServiceDomain", 0};
static const char *const M_MIDINetworkHost[] = {"+hostWithName:address:port:|ooQ|name,address,port", "+hostWithName:netService:|oo|name,netService", "+hostWithName:netServiceName:netServiceDomain:|ooo|name,netServiceName,netServiceDomain", 0};
cx_class_t MIDINetworkSession_c __asm__("OBJC_CLASS_$_MIDINetworkSession"), MIDINetworkSession_m __asm__("OBJC_METACLASS_$_MIDINetworkSession");
static const char *const P_MIDINetworkSession[] = {"w-B:enabled:isEnabled", "r-Q:networkPort", "r-o:networkName", "r-o:localName", "w-Q:connectionPolicy", 0};
static const char *const M_MIDINetworkSession[] = {"*defaultSession||", 0};
cx_class_t MIDIUMPCIProfile_c __asm__("OBJC_CLASS_$_MIDIUMPCIProfile"), MIDIUMPCIProfile_m __asm__("OBJC_METACLASS_$_MIDIUMPCIProfile");
static const char *const P_MIDIUMPCIProfile[] = {"r-o:name", "r-C:groupOffset", "r-C:firstChannel", "r-S:enabledChannelCount", "r-S:totalChannelCount", "r-B:isEnabled", 0};
static const char *const M_MIDIUMPCIProfile[] = {0};
cx_class_t MIDIUMPEndpoint_c __asm__("OBJC_CLASS_$_MIDIUMPEndpoint"), MIDIUMPEndpoint_m __asm__("OBJC_METACLASS_$_MIDIUMPEndpoint");
static const char *const P_MIDIUMPEndpoint[] = {"r-o:name", "r-I:MIDIDestination", "r-I:MIDISource", "r-o:deviceInfo", "r-o:productInstanceID", "r-B:hasStaticFunctionBlocks", "r-B:hasJRTSReceiveCapability", "r-B:hasJRTSTransmitCapability", "wco:functionBlocks", 0};
static const char *const M_MIDIUMPEndpoint[] = {0};
cx_class_t MIDIUMPEndpointManager_c __asm__("OBJC_CLASS_$_MIDIUMPEndpointManager"), MIDIUMPEndpointManager_m __asm__("OBJC_METACLASS_$_MIDIUMPEndpointManager");
static const char *const P_MIDIUMPEndpointManager[] = {"rco:UMPEndpoints", 0};
static const char *const M_MIDIUMPEndpointManager[] = {0};
cx_class_t MIDIUMPFunctionBlock_c __asm__("OBJC_CLASS_$_MIDIUMPFunctionBlock"), MIDIUMPFunctionBlock_m __asm__("OBJC_METACLASS_$_MIDIUMPFunctionBlock");
static const char *const P_MIDIUMPFunctionBlock[] = {"r-o:name", "r-C:functionBlockID", "r-C:firstGroup", "r-C:totalGroupsSpanned", "r-C:maxSysEx8Streams", "r-o:UMPEndpoint", "r-o:midiCIDevice", "r-B:isEnabled", 0};
static const char *const M_MIDIUMPFunctionBlock[] = {0};
cx_class_t MIDIUMPMutableEndpoint_c __asm__("OBJC_CLASS_$_MIDIUMPMutableEndpoint"), MIDIUMPMutableEndpoint_m __asm__("OBJC_METACLASS_$_MIDIUMPMutableEndpoint");
static const char *const P_MIDIUMPMutableEndpoint[] = {"wco:mutableFunctionBlocks", "r-B:isEnabled", 0};
static const char *const M_MIDIUMPMutableEndpoint[] = {0};
cx_class_t MIDIUMPMutableFunctionBlock_c __asm__("OBJC_CLASS_$_MIDIUMPMutableFunctionBlock"), MIDIUMPMutableFunctionBlock_m __asm__("OBJC_METACLASS_$_MIDIUMPMutableFunctionBlock");
static const char *const P_MIDIUMPMutableFunctionBlock[] = {"r-o:UMPEndpoint", 0};
static const char *const M_MIDIUMPMutableFunctionBlock[] = {0};

/* ---------------------------------------------------------------- CoreMediaIO */
cx_class_t CMIOExtensionClient_c __asm__("OBJC_CLASS_$_CMIOExtensionClient"), CMIOExtensionClient_m __asm__("OBJC_METACLASS_$_CMIOExtensionClient");
static const char *const P_CMIOExtensionClient[] = {"rco:clientID", "rco:signingID", 0};
static const char *const M_CMIOExtensionClient[] = {0};
cx_class_t CMIOExtensionPropertyAttributes_c __asm__("OBJC_CLASS_$_CMIOExtensionPropertyAttributes"), CMIOExtensionPropertyAttributes_m __asm__("OBJC_METACLASS_$_CMIOExtensionPropertyAttributes");
static const char *const P_CMIOExtensionPropertyAttributes[] = {"rco:minValue", "rco:maxValue", "rco:validValues", "r-B:readOnly:isReadOnly", 0};
static const char *const M_CMIOExtensionPropertyAttributes[] = {"+propertyAttributesWithMinValue:maxValue:validValues:readOnly:|oooB|minValue,maxValue,validValues,readOnly", "-initWithMinValue:maxValue:validValues:readOnly:|oooB|minValue,maxValue,validValues,readOnly", 0};
cx_class_t CMIOExtensionPropertyState_c __asm__("OBJC_CLASS_$_CMIOExtensionPropertyState"), CMIOExtensionPropertyState_m __asm__("OBJC_METACLASS_$_CMIOExtensionPropertyState");
static const char *const P_CMIOExtensionPropertyState[] = {"rco:value", "r-o:attributes", 0};
static const char *const M_CMIOExtensionPropertyState[] = {"+propertyStateWithValue:|o|value", "+propertyStateWithValue:attributes:|oo|value,attributes", "-initWithValue:|o|value", "-initWithValue:attributes:|oo|value,attributes", 0};
cx_class_t CMIOExtensionStreamCustomClockConfiguration_c __asm__("OBJC_CLASS_$_CMIOExtensionStreamCustomClockConfiguration"), CMIOExtensionStreamCustomClockConfiguration_m __asm__("OBJC_METACLASS_$_CMIOExtensionStreamCustomClockConfiguration");
static const char *const P_CMIOExtensionStreamCustomClockConfiguration[] = {"r-o:clockName", "r-o:sourceIdentifier", "r-I:numberOfEventsForRateSmoothing", "r-I:numberOfAveragesForRateSmoothing", 0};
static const char *const M_CMIOExtensionStreamCustomClockConfiguration[] = {0};

/* ---------------------------------------------------------------- CoreMotion */
cx_class_t CMLogItem_c __asm__("OBJC_CLASS_$_CMLogItem"), CMLogItem_m __asm__("OBJC_METACLASS_$_CMLogItem");
static const char *const P_CMLogItem[] = {"r-d:timestamp", 0};
static const char *const M_CMLogItem[] = {0};
cx_class_t CMAbsoluteAltitudeData_c __asm__("OBJC_CLASS_$_CMAbsoluteAltitudeData"), CMAbsoluteAltitudeData_m __asm__("OBJC_METACLASS_$_CMAbsoluteAltitudeData");
static const char *const P_CMAbsoluteAltitudeData[] = {"r-d:altitude", "r-d:accuracy", "r-d:precision", 0};
static const char *const M_CMAbsoluteAltitudeData[] = {0};
cx_class_t CMAccelerometerData_c __asm__("OBJC_CLASS_$_CMAccelerometerData"), CMAccelerometerData_m __asm__("OBJC_METACLASS_$_CMAccelerometerData");
static const char *const P_CMAccelerometerData[] = {"r-3:acceleration", 0};
static const char *const M_CMAccelerometerData[] = {0};
cx_class_t CMAltitudeData_c __asm__("OBJC_CLASS_$_CMAltitudeData"), CMAltitudeData_m __asm__("OBJC_METACLASS_$_CMAltitudeData");
static const char *const P_CMAltitudeData[] = {"r-o:relativeAltitude", "r-o:pressure", 0};
static const char *const M_CMAltitudeData[] = {0};
cx_class_t CMAmbientPressureData_c __asm__("OBJC_CLASS_$_CMAmbientPressureData"), CMAmbientPressureData_m __asm__("OBJC_METACLASS_$_CMAmbientPressureData");
static const char *const P_CMAmbientPressureData[] = {"r-o:pressure", "r-o:temperature", 0};
static const char *const M_CMAmbientPressureData[] = {0};
cx_class_t CMAttitude_c __asm__("OBJC_CLASS_$_CMAttitude"), CMAttitude_m __asm__("OBJC_METACLASS_$_CMAttitude");
static const char *const P_CMAttitude[] = {"r-d:roll", "r-d:pitch", "r-d:yaw", 0};
static const char *const M_CMAttitude[] = {0};
cx_class_t CMBatchedSensorManager_c __asm__("OBJC_CLASS_$_CMBatchedSensorManager"), CMBatchedSensorManager_m __asm__("OBJC_METACLASS_$_CMBatchedSensorManager");
static const char *const P_CMBatchedSensorManager[] = {"r-B:accelerometerActive:isAccelerometerActive", "r-q:accelerometerDataFrequency", "r-o:accelerometerBatch", "r-q:deviceMotionDataFrequency", "r-B:deviceMotionActive:isDeviceMotionActive", "r-o:deviceMotionBatch", 0};
static const char *const M_CMBatchedSensorManager[] = {0};
cx_class_t CMDeviceMotion_c __asm__("OBJC_CLASS_$_CMDeviceMotion"), CMDeviceMotion_m __asm__("OBJC_METACLASS_$_CMDeviceMotion");
static const char *const P_CMDeviceMotion[] = {"r-o:attitude", "r-3:rotationRate", "r-3:gravity", "r-3:userAcceleration", "r-d:heading", "r-d:headingAccuracy", "r-q:sensorLocation", 0};
static const char *const M_CMDeviceMotion[] = {0};
cx_class_t CMDyskineticSymptomResult_c __asm__("OBJC_CLASS_$_CMDyskineticSymptomResult"), CMDyskineticSymptomResult_m __asm__("OBJC_METACLASS_$_CMDyskineticSymptomResult");
static const char *const P_CMDyskineticSymptomResult[] = {"rco:startDate", "rco:endDate", "r-f:percentUnlikely", "r-f:percentLikely", 0};
static const char *const M_CMDyskineticSymptomResult[] = {0};
cx_class_t CMGyroData_c __asm__("OBJC_CLASS_$_CMGyroData"), CMGyroData_m __asm__("OBJC_METACLASS_$_CMGyroData");
static const char *const P_CMGyroData[] = {"r-3:rotationRate", 0};
static const char *const M_CMGyroData[] = {0};
cx_class_t CMHeadphoneActivityManager_c __asm__("OBJC_CLASS_$_CMHeadphoneActivityManager"), CMHeadphoneActivityManager_m __asm__("OBJC_METACLASS_$_CMHeadphoneActivityManager");
static const char *const P_CMHeadphoneActivityManager[] = {"r-B:activityAvailable:isActivityAvailable", "r-B:activityActive:isActivityActive", "r-B:statusAvailable:isStatusAvailable", "r-B:statusActive:isStatusActive", 0};
static const char *const M_CMHeadphoneActivityManager[] = {0};
cx_class_t CMHeadphoneMotionManager_c __asm__("OBJC_CLASS_$_CMHeadphoneMotionManager"), CMHeadphoneMotionManager_m __asm__("OBJC_METACLASS_$_CMHeadphoneMotionManager");
static const char *const P_CMHeadphoneMotionManager[] = {"w-o:delegate", "r-B:connectionStatusActive:isConnectionStatusActive", "r-B:deviceMotionAvailable:isDeviceMotionAvailable", "r-B:deviceMotionActive:isDeviceMotionActive", "r-o:deviceMotion", 0};
static const char *const M_CMHeadphoneMotionManager[] = {0};
cx_class_t CMHighFrequencyHeartRateData_c __asm__("OBJC_CLASS_$_CMHighFrequencyHeartRateData"), CMHighFrequencyHeartRateData_m __asm__("OBJC_METACLASS_$_CMHighFrequencyHeartRateData");
static const char *const P_CMHighFrequencyHeartRateData[] = {"r-d:heartRate", "r-q:confidence", "r-o:date", 0};
static const char *const M_CMHighFrequencyHeartRateData[] = {0};
cx_class_t CMMagnetometerData_c __asm__("OBJC_CLASS_$_CMMagnetometerData"), CMMagnetometerData_m __asm__("OBJC_METACLASS_$_CMMagnetometerData");
static const char *const P_CMMagnetometerData[] = {"r-3:magneticField", 0};
static const char *const M_CMMagnetometerData[] = {0};
cx_class_t CMMotionActivity_c __asm__("OBJC_CLASS_$_CMMotionActivity"), CMMotionActivity_m __asm__("OBJC_METACLASS_$_CMMotionActivity");
static const char *const P_CMMotionActivity[] = {"r-q:confidence", "r-o:startDate", "r-B:unknown", "r-B:stationary", "r-B:walking", "r-B:running", "r-B:automotive", "r-B:cycling", 0};
static const char *const M_CMMotionActivity[] = {0};
cx_class_t CMMotionActivityManager_c __asm__("OBJC_CLASS_$_CMMotionActivityManager"), CMMotionActivityManager_m __asm__("OBJC_METACLASS_$_CMMotionActivityManager");
static const char *const P_CMMotionActivityManager[] = {0};
static const char *const M_CMMotionActivityManager[] = {0};
cx_class_t CMOdometerData_c __asm__("OBJC_CLASS_$_CMOdometerData"), CMOdometerData_m __asm__("OBJC_METACLASS_$_CMOdometerData");
static const char *const P_CMOdometerData[] = {"r-o:startDate", "r-o:endDate", "r-d:deltaDistance", "r-d:deltaDistanceAccuracy", "r-d:speed", "r-o:gpsDate", "r-d:deltaAltitude", "r-d:verticalAccuracy", "r-q:originDevice", "r-o:slope", "r-o:maxAbsSlope", 0};
static const char *const M_CMOdometerData[] = {0};
cx_class_t CMPedometer_c __asm__("OBJC_CLASS_$_CMPedometer"), CMPedometer_m __asm__("OBJC_METACLASS_$_CMPedometer");
static const char *const P_CMPedometer[] = {0};
static const char *const M_CMPedometer[] = {0};
cx_class_t CMPedometerData_c __asm__("OBJC_CLASS_$_CMPedometerData"), CMPedometerData_m __asm__("OBJC_METACLASS_$_CMPedometerData");
static const char *const P_CMPedometerData[] = {"r-o:startDate", "r-o:endDate", "r-o:numberOfSteps", "r-o:distance", "r-o:floorsAscended", "r-o:floorsDescended", "r-o:currentPace", "r-o:currentCadence", "r-o:averageActivePace", 0};
static const char *const M_CMPedometerData[] = {0};
cx_class_t CMPedometerEvent_c __asm__("OBJC_CLASS_$_CMPedometerEvent"), CMPedometerEvent_m __asm__("OBJC_METACLASS_$_CMPedometerEvent");
static const char *const P_CMPedometerEvent[] = {"r-o:date", "r-q:type", 0};
static const char *const M_CMPedometerEvent[] = {0};
cx_class_t CMRecordedAccelerometerData_c __asm__("OBJC_CLASS_$_CMRecordedAccelerometerData"), CMRecordedAccelerometerData_m __asm__("OBJC_METACLASS_$_CMRecordedAccelerometerData");
static const char *const P_CMRecordedAccelerometerData[] = {"r-Q:identifier", "r-o:startDate", 0};
static const char *const M_CMRecordedAccelerometerData[] = {0};
cx_class_t CMRecordedDeviceMotion_c __asm__("OBJC_CLASS_$_CMRecordedDeviceMotion"), CMRecordedDeviceMotion_m __asm__("OBJC_METACLASS_$_CMRecordedDeviceMotion");
static const char *const P_CMRecordedDeviceMotion[] = {"r-Q:identifier", "r-o:startDate", 0};
static const char *const M_CMRecordedDeviceMotion[] = {0};
cx_class_t CMRecordedPressureData_c __asm__("OBJC_CLASS_$_CMRecordedPressureData"), CMRecordedPressureData_m __asm__("OBJC_METACLASS_$_CMRecordedPressureData");
static const char *const P_CMRecordedPressureData[] = {"r-Q:identifier", "r-o:startDate", 0};
static const char *const M_CMRecordedPressureData[] = {0};
cx_class_t CMRotationRateData_c __asm__("OBJC_CLASS_$_CMRotationRateData"), CMRotationRateData_m __asm__("OBJC_METACLASS_$_CMRotationRateData");
static const char *const P_CMRotationRateData[] = {"r-3:rotationRate", 0};
static const char *const M_CMRotationRateData[] = {0};
cx_class_t CMRecordedRotationRateData_c __asm__("OBJC_CLASS_$_CMRecordedRotationRateData"), CMRecordedRotationRateData_m __asm__("OBJC_METACLASS_$_CMRecordedRotationRateData");
static const char *const P_CMRecordedRotationRateData[] = {"r-o:startDate", 0};
static const char *const M_CMRecordedRotationRateData[] = {0};
cx_class_t CMSensorDataList_c __asm__("OBJC_CLASS_$_CMSensorDataList"), CMSensorDataList_m __asm__("OBJC_METACLASS_$_CMSensorDataList");
static const char *const P_CMSensorDataList[] = {0};
static const char *const M_CMSensorDataList[] = {0};
cx_class_t CMSensorRecorder_c __asm__("OBJC_CLASS_$_CMSensorRecorder"), CMSensorRecorder_m __asm__("OBJC_METACLASS_$_CMSensorRecorder");
static const char *const P_CMSensorRecorder[] = {0};
static const char *const M_CMSensorRecorder[] = {0};
cx_class_t CMStepCounter_c __asm__("OBJC_CLASS_$_CMStepCounter"), CMStepCounter_m __asm__("OBJC_METACLASS_$_CMStepCounter");
static const char *const P_CMStepCounter[] = {0};
static const char *const M_CMStepCounter[] = {0};
cx_class_t CMTremorResult_c __asm__("OBJC_CLASS_$_CMTremorResult"), CMTremorResult_m __asm__("OBJC_METACLASS_$_CMTremorResult");
static const char *const P_CMTremorResult[] = {"rco:startDate", "rco:endDate", "r-f:percentUnknown", "r-f:percentNone", "r-f:percentSlight", "r-f:percentMild", "r-f:percentModerate", "r-f:percentStrong", 0};
static const char *const M_CMTremorResult[] = {0};

/* ---------------------------------------------------------------- CryptoTokenKit */
cx_class_t TKTLVRecord_c __asm__("OBJC_CLASS_$_TKTLVRecord"), TKTLVRecord_m __asm__("OBJC_METACLASS_$_TKTLVRecord");
static const char *const P_TKTLVRecord[] = {"r-Q:tag", "r-o:value", "r-o:data", 0};
static const char *const M_TKTLVRecord[] = {"+recordFromData:|o|data", 0};
cx_class_t TKBERTLVRecord_c __asm__("OBJC_CLASS_$_TKBERTLVRecord"), TKBERTLVRecord_m __asm__("OBJC_METACLASS_$_TKBERTLVRecord");
static const char *const P_TKBERTLVRecord[] = {0};
static const char *const M_TKBERTLVRecord[] = {"-initWithTag:value:|Qo|tag,value", "-initWithTag:records:|Qo|tag,records", 0};
cx_class_t TKCompactTLVRecord_c __asm__("OBJC_CLASS_$_TKCompactTLVRecord"), TKCompactTLVRecord_m __asm__("OBJC_METACLASS_$_TKCompactTLVRecord");
static const char *const P_TKCompactTLVRecord[] = {0};
static const char *const M_TKCompactTLVRecord[] = {"-initWithTag:value:|Co|tag,value", 0};
cx_class_t TKSimpleTLVRecord_c __asm__("OBJC_CLASS_$_TKSimpleTLVRecord"), TKSimpleTLVRecord_m __asm__("OBJC_METACLASS_$_TKSimpleTLVRecord");
static const char *const P_TKSimpleTLVRecord[] = {0};
static const char *const M_TKSimpleTLVRecord[] = {"-initWithTag:value:|Co|tag,value", 0};
cx_class_t TKSmartCardATR_c __asm__("OBJC_CLASS_$_TKSmartCardATR"), TKSmartCardATR_m __asm__("OBJC_METACLASS_$_TKSmartCardATR");
static const char *const P_TKSmartCardATR[] = {"r-o:bytes", "r-o:protocols", "r-o:historicalBytes", "r-o:historicalRecords", 0};
static const char *const M_TKSmartCardATR[] = {"-initWithBytes:|o|bytes", "-initWithSource:|k|source", 0};
cx_class_t TKSmartCardATRInterfaceGroup_c __asm__("OBJC_CLASS_$_TKSmartCardATRInterfaceGroup"), TKSmartCardATRInterfaceGroup_m __asm__("OBJC_METACLASS_$_TKSmartCardATRInterfaceGroup");
static const char *const P_TKSmartCardATRInterfaceGroup[] = {"r-o:TA", "r-o:TB", "r-o:TC", "r-o:protocol", 0};
static const char *const M_TKSmartCardATRInterfaceGroup[] = {0};
cx_class_t TKSmartCardPINFormat_c __asm__("OBJC_CLASS_$_TKSmartCardPINFormat"), TKSmartCardPINFormat_m __asm__("OBJC_METACLASS_$_TKSmartCardPINFormat");
static const char *const P_TKSmartCardPINFormat[] = {"w-q:charset", "w-q:encoding", "w-q:minPINLength", "w-q:maxPINLength", "w-q:PINBlockByteLength", "w-q:PINJustification", "w-q:PINBitOffset", "w-q:PINLengthBitOffset", "w-q:PINLengthBitSize", 0};
static const char *const M_TKSmartCardPINFormat[] = {0};
cx_class_t TKSmartCardSlot_c __asm__("OBJC_CLASS_$_TKSmartCardSlot"), TKSmartCardSlot_m __asm__("OBJC_METACLASS_$_TKSmartCardSlot");
static const char *const P_TKSmartCardSlot[] = {"r-q:state", "r-o:ATR", "r-o:name", "r-q:maxInputLength", "r-q:maxOutputLength", 0};
static const char *const M_TKSmartCardSlot[] = {0};
cx_class_t TKToken_c __asm__("OBJC_CLASS_$_TKToken"), TKToken_m __asm__("OBJC_METACLASS_$_TKToken");
static const char *const P_TKToken[] = {"r-o:tokenDriver", "w-o:delegate", "r-o:configuration", "r-o:keychainContents", 0};
static const char *const M_TKToken[] = {"-initWithTokenDriver:instanceID:|oo|tokenDriver,instanceID", 0};
cx_class_t TKSmartCardToken_c __asm__("OBJC_CLASS_$_TKSmartCardToken"), TKSmartCardToken_m __asm__("OBJC_METACLASS_$_TKSmartCardToken");
static const char *const P_TKSmartCardToken[] = {"r-o:AID", 0};
static const char *const M_TKSmartCardToken[] = {"-initWithSmartCard:AID:instanceID:tokenDriver:|oooo|smartCard,AID,instanceID,tokenDriver", "-initWithTokenDriver:instanceID:|oo|tokenDriver,instanceID", 0};
cx_class_t TKTokenDriver_c __asm__("OBJC_CLASS_$_TKTokenDriver"), TKTokenDriver_m __asm__("OBJC_METACLASS_$_TKTokenDriver");
static const char *const P_TKTokenDriver[] = {"w-o:delegate", 0};
static const char *const M_TKTokenDriver[] = {0};
cx_class_t TKSmartCardTokenDriver_c __asm__("OBJC_CLASS_$_TKSmartCardTokenDriver"), TKSmartCardTokenDriver_m __asm__("OBJC_METACLASS_$_TKSmartCardTokenDriver");
static const char *const P_TKSmartCardTokenDriver[] = {0};
static const char *const M_TKSmartCardTokenDriver[] = {0};
cx_class_t TKTokenSession_c __asm__("OBJC_CLASS_$_TKTokenSession"), TKTokenSession_m __asm__("OBJC_METACLASS_$_TKTokenSession");
static const char *const P_TKTokenSession[] = {"r-o:token", "w-o:delegate", 0};
static const char *const M_TKTokenSession[] = {"-initWithToken:|o|token", 0};
cx_class_t TKSmartCardTokenSession_c __asm__("OBJC_CLASS_$_TKSmartCardTokenSession"), TKSmartCardTokenSession_m __asm__("OBJC_METACLASS_$_TKSmartCardTokenSession");
static const char *const P_TKSmartCardTokenSession[] = {"r-o:smartCard", 0};
static const char *const M_TKSmartCardTokenSession[] = {0};
cx_class_t TKSmartCardUserInteraction_c __asm__("OBJC_CLASS_$_TKSmartCardUserInteraction"), TKSmartCardUserInteraction_m __asm__("OBJC_METACLASS_$_TKSmartCardUserInteraction");
static const char *const P_TKSmartCardUserInteraction[] = {"w-o:delegate", "w-d:initialTimeout", "w-d:interactionTimeout", 0};
static const char *const M_TKSmartCardUserInteraction[] = {0};
cx_class_t TKSmartCardUserInteractionForPINOperation_c __asm__("OBJC_CLASS_$_TKSmartCardUserInteractionForPINOperation"), TKSmartCardUserInteractionForPINOperation_m __asm__("OBJC_METACLASS_$_TKSmartCardUserInteractionForPINOperation");
static const char *const P_TKSmartCardUserInteractionForPINOperation[] = {"w-Q:PINCompletion", "w-o:PINMessageIndices", "w-o:locale", "w-S:resultSW", "w-o:resultData", 0};
static const char *const M_TKSmartCardUserInteractionForPINOperation[] = {0};
cx_class_t TKSmartCardUserInteractionForSecurePINChange_c __asm__("OBJC_CLASS_$_TKSmartCardUserInteractionForSecurePINChange"), TKSmartCardUserInteractionForSecurePINChange_m __asm__("OBJC_METACLASS_$_TKSmartCardUserInteractionForSecurePINChange");
static const char *const P_TKSmartCardUserInteractionForSecurePINChange[] = {"w-Q:PINConfirmation", 0};
static const char *const M_TKSmartCardUserInteractionForSecurePINChange[] = {0};
cx_class_t TKSmartCardUserInteractionForSecurePINVerification_c __asm__("OBJC_CLASS_$_TKSmartCardUserInteractionForSecurePINVerification"), TKSmartCardUserInteractionForSecurePINVerification_m __asm__("OBJC_METACLASS_$_TKSmartCardUserInteractionForSecurePINVerification");
static const char *const P_TKSmartCardUserInteractionForSecurePINVerification[] = {0};
static const char *const M_TKSmartCardUserInteractionForSecurePINVerification[] = {0};
cx_class_t TKTokenAuthOperation_c __asm__("OBJC_CLASS_$_TKTokenAuthOperation"), TKTokenAuthOperation_m __asm__("OBJC_METACLASS_$_TKTokenAuthOperation");
static const char *const P_TKTokenAuthOperation[] = {0};
static const char *const M_TKTokenAuthOperation[] = {0};
cx_class_t TKTokenConfiguration_c __asm__("OBJC_CLASS_$_TKTokenConfiguration"), TKTokenConfiguration_m __asm__("OBJC_METACLASS_$_TKTokenConfiguration");
static const char *const P_TKTokenConfiguration[] = {"r-o:instanceID", "wco:configurationData", "wco:keychainItems", 0};
static const char *const M_TKTokenConfiguration[] = {0};
cx_class_t TKTokenDriverConfiguration_c __asm__("OBJC_CLASS_$_TKTokenDriverConfiguration"), TKTokenDriverConfiguration_m __asm__("OBJC_METACLASS_$_TKTokenDriverConfiguration");
static const char *const P_TKTokenDriverConfiguration[] = {"r-o:classID", "rco:tokenConfigurations", 0};
static const char *const M_TKTokenDriverConfiguration[] = {0};
cx_class_t TKTokenKeyAlgorithm_c __asm__("OBJC_CLASS_$_TKTokenKeyAlgorithm"), TKTokenKeyAlgorithm_m __asm__("OBJC_METACLASS_$_TKTokenKeyAlgorithm");
static const char *const P_TKTokenKeyAlgorithm[] = {0};
static const char *const M_TKTokenKeyAlgorithm[] = {0};
cx_class_t TKTokenKeyExchangeParameters_c __asm__("OBJC_CLASS_$_TKTokenKeyExchangeParameters"), TKTokenKeyExchangeParameters_m __asm__("OBJC_METACLASS_$_TKTokenKeyExchangeParameters");
static const char *const P_TKTokenKeyExchangeParameters[] = {"r-q:requestedSize", "rco:sharedInfo", 0};
static const char *const M_TKTokenKeyExchangeParameters[] = {0};
cx_class_t TKTokenKeychainItem_c __asm__("OBJC_CLASS_$_TKTokenKeychainItem"), TKTokenKeychainItem_m __asm__("OBJC_METACLASS_$_TKTokenKeychainItem");
static const char *const P_TKTokenKeychainItem[] = {"rco:objectID", "wco:label", "wco:constraints", 0};
static const char *const M_TKTokenKeychainItem[] = {"-initWithObjectID:|o|objectID", 0};
cx_class_t TKTokenKeychainCertificate_c __asm__("OBJC_CLASS_$_TKTokenKeychainCertificate"), TKTokenKeychainCertificate_m __asm__("OBJC_METACLASS_$_TKTokenKeychainCertificate");
static const char *const P_TKTokenKeychainCertificate[] = {"rco:data", 0};
static const char *const M_TKTokenKeychainCertificate[] = {"-initWithObjectID:|o|objectID", 0};
cx_class_t TKTokenKeychainContents_c __asm__("OBJC_CLASS_$_TKTokenKeychainContents"), TKTokenKeychainContents_m __asm__("OBJC_METACLASS_$_TKTokenKeychainContents");
static const char *const P_TKTokenKeychainContents[] = {"rco:items", 0};
static const char *const M_TKTokenKeychainContents[] = {0};
cx_class_t TKTokenKeychainKey_c __asm__("OBJC_CLASS_$_TKTokenKeychainKey"), TKTokenKeychainKey_m __asm__("OBJC_METACLASS_$_TKTokenKeychainKey");
static const char *const P_TKTokenKeychainKey[] = {"wco:keyType", "wco:applicationTag", "w-q:keySizeInBits", "wco:publicKeyData", "wco:publicKeyHash", "w-B:canDecrypt", "w-B:canSign", "w-B:canPerformKeyExchange", "w-B:suitableForLogin:isSuitableForLogin", 0};
static const char *const M_TKTokenKeychainKey[] = {"-initWithObjectID:|o|objectID", 0};
cx_class_t TKTokenPasswordAuthOperation_c __asm__("OBJC_CLASS_$_TKTokenPasswordAuthOperation"), TKTokenPasswordAuthOperation_m __asm__("OBJC_METACLASS_$_TKTokenPasswordAuthOperation");
static const char *const P_TKTokenPasswordAuthOperation[] = {"wco:password", 0};
static const char *const M_TKTokenPasswordAuthOperation[] = {0};
cx_class_t TKTokenSmartCardPINAuthOperation_c __asm__("OBJC_CLASS_$_TKTokenSmartCardPINAuthOperation"), TKTokenSmartCardPINAuthOperation_m __asm__("OBJC_METACLASS_$_TKTokenSmartCardPINAuthOperation");
static const char *const P_TKTokenSmartCardPINAuthOperation[] = {"w-o:PINFormat", "wco:APDUTemplate", "w-q:PINByteOffset", "w-o:smartCard", "wco:PIN", 0};
static const char *const M_TKTokenSmartCardPINAuthOperation[] = {0};
cx_class_t TKTokenWatcherTokenInfo_c __asm__("OBJC_CLASS_$_TKTokenWatcherTokenInfo"), TKTokenWatcherTokenInfo_m __asm__("OBJC_METACLASS_$_TKTokenWatcherTokenInfo");
static const char *const P_TKTokenWatcherTokenInfo[] = {"r-o:tokenID", "r-o:slotName", "r-o:driverName", 0};
static const char *const M_TKTokenWatcherTokenInfo[] = {0};

/* ---------------------------------------------------------------- DataDetection */
cx_class_t DDMatchCalendarEvent_c __asm__("OBJC_CLASS_$_DDMatchCalendarEvent"), DDMatchCalendarEvent_m __asm__("OBJC_METACLASS_$_DDMatchCalendarEvent");
static const char *const P_DDMatchCalendarEvent[] = {"r-B:allDay:isAllDay", "r-o:startDate", "r-o:startTimeZone", "r-o:endDate", "r-o:endTimeZone", 0};
static const char *const M_DDMatchCalendarEvent[] = {0};
cx_class_t DDMatchFlightNumber_c __asm__("OBJC_CLASS_$_DDMatchFlightNumber"), DDMatchFlightNumber_m __asm__("OBJC_METACLASS_$_DDMatchFlightNumber");
static const char *const P_DDMatchFlightNumber[] = {"r-o:airline", "r-o:flightNumber", 0};
static const char *const M_DDMatchFlightNumber[] = {0};
cx_class_t DDMatchMoneyAmount_c __asm__("OBJC_CLASS_$_DDMatchMoneyAmount"), DDMatchMoneyAmount_m __asm__("OBJC_METACLASS_$_DDMatchMoneyAmount");
static const char *const P_DDMatchMoneyAmount[] = {"r-o:currency", "r-d:amount", 0};
static const char *const M_DDMatchMoneyAmount[] = {0};
cx_class_t DDMatchPostalAddress_c __asm__("OBJC_CLASS_$_DDMatchPostalAddress"), DDMatchPostalAddress_m __asm__("OBJC_METACLASS_$_DDMatchPostalAddress");
static const char *const P_DDMatchPostalAddress[] = {"r-o:street", "r-o:city", "r-o:state", "r-o:postalCode", "r-o:country", 0};
static const char *const M_DDMatchPostalAddress[] = {0};
cx_class_t DDMatchShipmentTrackingNumber_c __asm__("OBJC_CLASS_$_DDMatchShipmentTrackingNumber"), DDMatchShipmentTrackingNumber_m __asm__("OBJC_METACLASS_$_DDMatchShipmentTrackingNumber");
static const char *const P_DDMatchShipmentTrackingNumber[] = {"r-o:carrier", "r-o:trackingNumber", 0};
static const char *const M_DDMatchShipmentTrackingNumber[] = {0};

/* ---------------------------------------------------------------- DiscRecordingUI */
cx_class_t DRBurnProgressPanel_c __asm__("OBJC_CLASS_$_DRBurnProgressPanel"), DRBurnProgressPanel_m __asm__("OBJC_METACLASS_$_DRBurnProgressPanel");
static const char *const P_DRBurnProgressPanel[] = {0};
static const char *const M_DRBurnProgressPanel[] = {"+progressPanel||", 0};
cx_class_t DRSetupPanel_c __asm__("OBJC_CLASS_$_DRSetupPanel"), DRSetupPanel_m __asm__("OBJC_METACLASS_$_DRSetupPanel");
static const char *const P_DRSetupPanel[] = {0};
static const char *const M_DRSetupPanel[] = {"-initWithNibName:|o|nibName", 0};
cx_class_t DRBurnSetupPanel_c __asm__("OBJC_CLASS_$_DRBurnSetupPanel"), DRBurnSetupPanel_m __asm__("OBJC_METACLASS_$_DRBurnSetupPanel");
static const char *const P_DRBurnSetupPanel[] = {0};
static const char *const M_DRBurnSetupPanel[] = {"+setupPanel||", 0};
cx_class_t DREraseProgressPanel_c __asm__("OBJC_CLASS_$_DREraseProgressPanel"), DREraseProgressPanel_m __asm__("OBJC_METACLASS_$_DREraseProgressPanel");
static const char *const P_DREraseProgressPanel[] = {0};
static const char *const M_DREraseProgressPanel[] = {"+progressPanel||", 0};
cx_class_t DREraseSetupPanel_c __asm__("OBJC_CLASS_$_DREraseSetupPanel"), DREraseSetupPanel_m __asm__("OBJC_METACLASS_$_DREraseSetupPanel");
static const char *const P_DREraseSetupPanel[] = {0};
static const char *const M_DREraseSetupPanel[] = {"+setupPanel||", 0};

/* ---------------------------------------------------------------- EventKit */
cx_class_t EKObject_c __asm__("OBJC_CLASS_$_EKObject"), EKObject_m __asm__("OBJC_METACLASS_$_EKObject");
static const char *const P_EKObject[] = {"r-B:hasChanges", "r-B:new:isNew", 0};
static const char *const M_EKObject[] = {0};
cx_class_t EKCalendarItem_c __asm__("OBJC_CLASS_$_EKCalendarItem"), EKCalendarItem_m __asm__("OBJC_METACLASS_$_EKCalendarItem");
static const char *const P_EKCalendarItem[] = {"w-o:calendar", "r-o:calendarItemIdentifier", "r-o:calendarItemExternalIdentifier", "wco:title", "wco:location", "wco:notes", "wco:URL", "r-o:lastModifiedDate", "r-o:creationDate", "wco:timeZone", "r-B:hasAlarms", "r-B:hasRecurrenceRules", "r-B:hasAttendees", "r-B:hasNotes", "r-o:attendees", "wco:alarms", "wco:recurrenceRules", 0};
static const char *const M_EKCalendarItem[] = {0};
cx_class_t EKVirtualConferenceDescriptor_c __asm__("OBJC_CLASS_$_EKVirtualConferenceDescriptor"), EKVirtualConferenceDescriptor_m __asm__("OBJC_METACLASS_$_EKVirtualConferenceDescriptor");
static const char *const P_EKVirtualConferenceDescriptor[] = {"rco:title", "rco:URLDescriptors", "rco:conferenceDetails", 0};
static const char *const M_EKVirtualConferenceDescriptor[] = {"-initWithTitle:URLDescriptors:conferenceDetails:|ooo|title,URLDescriptors,conferenceDetails", 0};
cx_class_t EKVirtualConferenceProvider_c __asm__("OBJC_CLASS_$_EKVirtualConferenceProvider"), EKVirtualConferenceProvider_m __asm__("OBJC_METACLASS_$_EKVirtualConferenceProvider");
static const char *const P_EKVirtualConferenceProvider[] = {0};
static const char *const M_EKVirtualConferenceProvider[] = {0};
cx_class_t EKVirtualConferenceRoomTypeDescriptor_c __asm__("OBJC_CLASS_$_EKVirtualConferenceRoomTypeDescriptor"), EKVirtualConferenceRoomTypeDescriptor_m __asm__("OBJC_METACLASS_$_EKVirtualConferenceRoomTypeDescriptor");
static const char *const P_EKVirtualConferenceRoomTypeDescriptor[] = {"rco:title", "rco:identifier", 0};
static const char *const M_EKVirtualConferenceRoomTypeDescriptor[] = {"-initWithTitle:identifier:|oo|title,identifier", 0};
cx_class_t EKVirtualConferenceURLDescriptor_c __asm__("OBJC_CLASS_$_EKVirtualConferenceURLDescriptor"), EKVirtualConferenceURLDescriptor_m __asm__("OBJC_METACLASS_$_EKVirtualConferenceURLDescriptor");
static const char *const P_EKVirtualConferenceURLDescriptor[] = {"rco:title", "rco:URL", 0};
static const char *const M_EKVirtualConferenceURLDescriptor[] = {"-initWithTitle:URL:|oo|title,URL", 0};

/* ---------------------------------------------------------------- ExecutionPolicy */
cx_class_t EPDeveloperTool_c __asm__("OBJC_CLASS_$_EPDeveloperTool"), EPDeveloperTool_m __asm__("OBJC_METACLASS_$_EPDeveloperTool");
static const char *const P_EPDeveloperTool[] = {"r-q:authorizationStatus", 0};
static const char *const M_EPDeveloperTool[] = {0};
cx_class_t EPExecutionPolicy_c __asm__("OBJC_CLASS_$_EPExecutionPolicy"), EPExecutionPolicy_m __asm__("OBJC_METACLASS_$_EPExecutionPolicy");
static const char *const P_EPExecutionPolicy[] = {0};
static const char *const M_EPExecutionPolicy[] = {0};

/* ---------------------------------------------------------------- ExternalAccessory */
cx_class_t EAAccessory_c __asm__("OBJC_CLASS_$_EAAccessory"), EAAccessory_m __asm__("OBJC_METACLASS_$_EAAccessory");
static const char *const P_EAAccessory[] = {"r-B:connected:isConnected", "r-Q:connectionID", "r-o:manufacturer", "r-o:name", "r-o:modelNumber", "r-o:serialNumber", "r-o:firmwareRevision", "r-o:hardwareRevision", "r-o:dockType", "r-o:protocolStrings", "w-o:delegate", 0};
static const char *const M_EAAccessory[] = {0};
cx_class_t EAAccessoryManager_c __asm__("OBJC_CLASS_$_EAAccessoryManager"), EAAccessoryManager_m __asm__("OBJC_METACLASS_$_EAAccessoryManager");
static const char *const P_EAAccessoryManager[] = {"r-o:connectedAccessories", 0};
static const char *const M_EAAccessoryManager[] = {"*sharedAccessoryManager||", 0};
cx_class_t EASession_c __asm__("OBJC_CLASS_$_EASession"), EASession_m __asm__("OBJC_METACLASS_$_EASession");
static const char *const P_EASession[] = {"r-o:accessory", "r-o:protocolString", "r-o:inputStream", "r-o:outputStream", 0};
static const char *const M_EASession[] = {"-initWithAccessory:forProtocol:|oo|accessory,protocolString", 0};

/* ---------------------------------------------------------------- FSKit */
cx_class_t FSVolumeHandlerResult_c __asm__("OBJC_CLASS_$_FSVolumeHandlerResult"), FSVolumeHandlerResult_m __asm__("OBJC_METACLASS_$_FSVolumeHandlerResult");
static const char *const P_FSVolumeHandlerResult[] = {0};
static const char *const M_FSVolumeHandlerResult[] = {0};
cx_class_t FSActivateResult_c __asm__("OBJC_CLASS_$_FSActivateResult"), FSActivateResult_m __asm__("OBJC_METACLASS_$_FSActivateResult");
static const char *const P_FSActivateResult[] = {0};
static const char *const M_FSActivateResult[] = {"-initWithRootItem:|o|rootItem", 0};
cx_class_t FSResource_c __asm__("OBJC_CLASS_$_FSResource"), FSResource_m __asm__("OBJC_METACLASS_$_FSResource");
static const char *const P_FSResource[] = {"r-B:revoked:isRevoked", 0};
static const char *const M_FSResource[] = {0};
cx_class_t FSBlockDeviceResource_c __asm__("OBJC_CLASS_$_FSBlockDeviceResource"), FSBlockDeviceResource_m __asm__("OBJC_METACLASS_$_FSBlockDeviceResource");
static const char *const P_FSBlockDeviceResource[] = {"rco:BSDName", "r-B:writable:isWritable", "r-Q:blockSize", "r-Q:blockCount", "r-Q:physicalBlockSize", 0};
static const char *const M_FSBlockDeviceResource[] = {0};
cx_class_t FSBlockmapResult_c __asm__("OBJC_CLASS_$_FSBlockmapResult"), FSBlockmapResult_m __asm__("OBJC_METACLASS_$_FSBlockmapResult");
static const char *const P_FSBlockmapResult[] = {0};
static const char *const M_FSBlockmapResult[] = {"-initWithFreeSpace:|o|freeSpace", 0};
cx_class_t FSCheckAccessResult_c __asm__("OBJC_CLASS_$_FSCheckAccessResult"), FSCheckAccessResult_m __asm__("OBJC_METACLASS_$_FSCheckAccessResult");
static const char *const P_FSCheckAccessResult[] = {0};
static const char *const M_FSCheckAccessResult[] = {"-initWithAccessAllowed:|B|accessAllowed", 0};
cx_class_t FSCompleteIOResult_c __asm__("OBJC_CLASS_$_FSCompleteIOResult"), FSCompleteIOResult_m __asm__("OBJC_METACLASS_$_FSCompleteIOResult");
static const char *const P_FSCompleteIOResult[] = {0};
static const char *const M_FSCompleteIOResult[] = {"-initWithAttributes:|o|attributes", 0};
cx_class_t FSContext_c __asm__("OBJC_CLASS_$_FSContext"), FSContext_m __asm__("OBJC_METACLASS_$_FSContext");
static const char *const P_FSContext[] = {"r-q:realUserID", "r-q:effectiveUserID", "r-q:realGroupID", "r-q:effectiveGroupID", 0};
static const char *const M_FSContext[] = {0};
cx_class_t FSCreateItemResult_c __asm__("OBJC_CLASS_$_FSCreateItemResult"), FSCreateItemResult_m __asm__("OBJC_METACLASS_$_FSCreateItemResult");
static const char *const P_FSCreateItemResult[] = {0};
static const char *const M_FSCreateItemResult[] = {0};
cx_class_t FSCreateFileKOIOResult_c __asm__("OBJC_CLASS_$_FSCreateFileKOIOResult"), FSCreateFileKOIOResult_m __asm__("OBJC_METACLASS_$_FSCreateFileKOIOResult");
static const char *const P_FSCreateFileKOIOResult[] = {0};
static const char *const M_FSCreateFileKOIOResult[] = {0};
cx_class_t FSCreateLinkResult_c __asm__("OBJC_CLASS_$_FSCreateLinkResult"), FSCreateLinkResult_m __asm__("OBJC_METACLASS_$_FSCreateLinkResult");
static const char *const P_FSCreateLinkResult[] = {0};
static const char *const M_FSCreateLinkResult[] = {"-initWithLinkName:linkAttributes:directoryAttributes:freeSpace:|oooo|linkName,linkAttributes,directoryAttributes,freeSpace", 0};
cx_class_t FSCreateSymlinkResult_c __asm__("OBJC_CLASS_$_FSCreateSymlinkResult"), FSCreateSymlinkResult_m __asm__("OBJC_METACLASS_$_FSCreateSymlinkResult");
static const char *const P_FSCreateSymlinkResult[] = {0};
static const char *const M_FSCreateSymlinkResult[] = {0};
cx_class_t FSDeactivateItemResult_c __asm__("OBJC_CLASS_$_FSDeactivateItemResult"), FSDeactivateItemResult_m __asm__("OBJC_METACLASS_$_FSDeactivateItemResult");
static const char *const P_FSDeactivateItemResult[] = {0};
static const char *const M_FSDeactivateItemResult[] = {"-initWithFreeSpace:|o|freeSpace", 0};
cx_class_t FSDirectoryEntryPacker_c __asm__("OBJC_CLASS_$_FSDirectoryEntryPacker"), FSDirectoryEntryPacker_m __asm__("OBJC_METACLASS_$_FSDirectoryEntryPacker");
static const char *const P_FSDirectoryEntryPacker[] = {0};
static const char *const M_FSDirectoryEntryPacker[] = {0};
cx_class_t FSEntityIdentifier_c __asm__("OBJC_CLASS_$_FSEntityIdentifier"), FSEntityIdentifier_m __asm__("OBJC_METACLASS_$_FSEntityIdentifier");
static const char *const P_FSEntityIdentifier[] = {"wco:uuid", "wco:qualifier", 0};
static const char *const M_FSEntityIdentifier[] = {"-initWithUUID:|o|uuid", "-initWithUUID:qualifier:|oQ|uuid,qualifier", "-initWithUUID:data:|oo|uuid,qualifierData", "-initWithUUID:qualifierData:|oo|uuid,qualifierData", 0};
cx_class_t FSEnumerateDirectoryResult_c __asm__("OBJC_CLASS_$_FSEnumerateDirectoryResult"), FSEnumerateDirectoryResult_m __asm__("OBJC_METACLASS_$_FSEnumerateDirectoryResult");
static const char *const P_FSEnumerateDirectoryResult[] = {0};
static const char *const M_FSEnumerateDirectoryResult[] = {"-initWithVerifier:|Q|currentVerifier", 0};
cx_class_t FSExtentPacker_c __asm__("OBJC_CLASS_$_FSExtentPacker"), FSExtentPacker_m __asm__("OBJC_METACLASS_$_FSExtentPacker");
static const char *const P_FSExtentPacker[] = {0};
static const char *const M_FSExtentPacker[] = {0};
cx_class_t FSFileSystem_c __asm__("OBJC_CLASS_$_FSFileSystem"), FSFileSystem_m __asm__("OBJC_METACLASS_$_FSFileSystem");
static const char *const P_FSFileSystem[] = {0};
static const char *const M_FSFileSystem[] = {0};
cx_class_t FSFreeSpace_c __asm__("OBJC_CLASS_$_FSFreeSpace"), FSFreeSpace_m __asm__("OBJC_METACLASS_$_FSFreeSpace");
static const char *const P_FSFreeSpace[] = {0};
static const char *const M_FSFreeSpace[] = {0};
cx_class_t FSGenericURLResource_c __asm__("OBJC_CLASS_$_FSGenericURLResource"), FSGenericURLResource_m __asm__("OBJC_METACLASS_$_FSGenericURLResource");
static const char *const P_FSGenericURLResource[] = {"rco:url", 0};
static const char *const M_FSGenericURLResource[] = {"-initWithURL:|o|url", 0};
cx_class_t FSGetAttributesResult_c __asm__("OBJC_CLASS_$_FSGetAttributesResult"), FSGetAttributesResult_m __asm__("OBJC_METACLASS_$_FSGetAttributesResult");
static const char *const P_FSGetAttributesResult[] = {0};
static const char *const M_FSGetAttributesResult[] = {"-initWithAttributes:|o|attributes", 0};
cx_class_t FSGetXattrResult_c __asm__("OBJC_CLASS_$_FSGetXattrResult"), FSGetXattrResult_m __asm__("OBJC_METACLASS_$_FSGetXattrResult");
static const char *const P_FSGetXattrResult[] = {0};
static const char *const M_FSGetXattrResult[] = {"-initWithXattrValue:|o|value", 0};
cx_class_t FSItemGetAttributesRequest_c __asm__("OBJC_CLASS_$_FSItemGetAttributesRequest"), FSItemGetAttributesRequest_m __asm__("OBJC_METACLASS_$_FSItemGetAttributesRequest");
static const char *const P_FSItemGetAttributesRequest[] = {"w-q:wantedAttributes", 0};
static const char *const M_FSItemGetAttributesRequest[] = {0};
cx_class_t FSItemSetAttributesRequest_c __asm__("OBJC_CLASS_$_FSItemSetAttributesRequest"), FSItemSetAttributesRequest_m __asm__("OBJC_METACLASS_$_FSItemSetAttributesRequest");
static const char *const P_FSItemSetAttributesRequest[] = {"w-q:consumedAttributes", 0};
static const char *const M_FSItemSetAttributesRequest[] = {0};
cx_class_t FSListXattrsResult_c __asm__("OBJC_CLASS_$_FSListXattrsResult"), FSListXattrsResult_m __asm__("OBJC_METACLASS_$_FSListXattrsResult");
static const char *const P_FSListXattrsResult[] = {0};
static const char *const M_FSListXattrsResult[] = {"-initWithXattrNames:|o|xattrNames", 0};
cx_class_t FSLookupItemResult_c __asm__("OBJC_CLASS_$_FSLookupItemResult"), FSLookupItemResult_m __asm__("OBJC_METACLASS_$_FSLookupItemResult");
static const char *const P_FSLookupItemResult[] = {0};
static const char *const M_FSLookupItemResult[] = {"-initWithFoundItem:itemName:itemAttributes:|ooo|foundItem,itemName,itemAttributes", 0};
cx_class_t FSLookupItemKOIOResult_c __asm__("OBJC_CLASS_$_FSLookupItemKOIOResult"), FSLookupItemKOIOResult_m __asm__("OBJC_METACLASS_$_FSLookupItemKOIOResult");
static const char *const P_FSLookupItemKOIOResult[] = {0};
static const char *const M_FSLookupItemKOIOResult[] = {0};
cx_class_t FSMetadataRange_c __asm__("OBJC_CLASS_$_FSMetadataRange"), FSMetadataRange_m __asm__("OBJC_METACLASS_$_FSMetadataRange");
static const char *const P_FSMetadataRange[] = {"r-q:startOffset", "r-Q:segmentLength", "r-Q:segmentCount", 0};
static const char *const M_FSMetadataRange[] = {"-initWithOffset:segmentLength:segmentCount:|qQQ|startOffset,segmentLength,segmentCount", "+rangeWithOffset:segmentLength:segmentCount:|qQQ|startOffset,segmentLength,segmentCount", 0};
cx_class_t FSModuleIdentity_c __asm__("OBJC_CLASS_$_FSModuleIdentity"), FSModuleIdentity_m __asm__("OBJC_METACLASS_$_FSModuleIdentity");
static const char *const P_FSModuleIdentity[] = {0};
static const char *const M_FSModuleIdentity[] = {0};
cx_class_t FSMutableFileDataBuffer_c __asm__("OBJC_CLASS_$_FSMutableFileDataBuffer"), FSMutableFileDataBuffer_m __asm__("OBJC_METACLASS_$_FSMutableFileDataBuffer");
static const char *const P_FSMutableFileDataBuffer[] = {0};
static const char *const M_FSMutableFileDataBuffer[] = {0};
cx_class_t FSOpenItemResult_c __asm__("OBJC_CLASS_$_FSOpenItemResult"), FSOpenItemResult_m __asm__("OBJC_METACLASS_$_FSOpenItemResult");
static const char *const P_FSOpenItemResult[] = {0};
static const char *const M_FSOpenItemResult[] = {"-initWithGrantedCoherency:|q|grantedCoherency", 0};
cx_class_t FSPathURLResource_c __asm__("OBJC_CLASS_$_FSPathURLResource"), FSPathURLResource_m __asm__("OBJC_METACLASS_$_FSPathURLResource");
static const char *const P_FSPathURLResource[] = {"rco:url", "r-B:writable:isWritable", 0};
static const char *const M_FSPathURLResource[] = {"-initWithURL:writable:|oB|URL,writable", 0};
cx_class_t FSPreallocateResult_c __asm__("OBJC_CLASS_$_FSPreallocateResult"), FSPreallocateResult_m __asm__("OBJC_METACLASS_$_FSPreallocateResult");
static const char *const P_FSPreallocateResult[] = {0};
static const char *const M_FSPreallocateResult[] = {"-initWithBytesAllocated:itemAttributes:freeSpace:|Qoo|bytesAllocated,attributes,freeSpace", 0};
cx_class_t FSPreallocateKOIOResult_c __asm__("OBJC_CLASS_$_FSPreallocateKOIOResult"), FSPreallocateKOIOResult_m __asm__("OBJC_METACLASS_$_FSPreallocateKOIOResult");
static const char *const P_FSPreallocateKOIOResult[] = {0};
static const char *const M_FSPreallocateKOIOResult[] = {0};
cx_class_t FSReadFileResult_c __asm__("OBJC_CLASS_$_FSReadFileResult"), FSReadFileResult_m __asm__("OBJC_METACLASS_$_FSReadFileResult");
static const char *const P_FSReadFileResult[] = {0};
static const char *const M_FSReadFileResult[] = {"-initWithBytesRead:itemAttributes:|Qo|actuallyRead,attributes", 0};
cx_class_t FSReadSymlinkResult_c __asm__("OBJC_CLASS_$_FSReadSymlinkResult"), FSReadSymlinkResult_m __asm__("OBJC_METACLASS_$_FSReadSymlinkResult");
static const char *const P_FSReadSymlinkResult[] = {0};
static const char *const M_FSReadSymlinkResult[] = {"-initWithContents:symlinkAttributes:|oo|contents,attributes", 0};
cx_class_t FSRemoveItemResult_c __asm__("OBJC_CLASS_$_FSRemoveItemResult"), FSRemoveItemResult_m __asm__("OBJC_METACLASS_$_FSRemoveItemResult");
static const char *const P_FSRemoveItemResult[] = {0};
static const char *const M_FSRemoveItemResult[] = {"-initWithItemAttributes:directoryAttributes:freeSpace:|ooo|itemAttributes,directoryAttributes,freeSpace", 0};
cx_class_t FSRenameItemResult_c __asm__("OBJC_CLASS_$_FSRenameItemResult"), FSRenameItemResult_m __asm__("OBJC_METACLASS_$_FSRenameItemResult");
static const char *const P_FSRenameItemResult[] = {0};
static const char *const M_FSRenameItemResult[] = {0};
cx_class_t FSSeekRegionResult_c __asm__("OBJC_CLASS_$_FSSeekRegionResult"), FSSeekRegionResult_m __asm__("OBJC_METACLASS_$_FSSeekRegionResult");
static const char *const P_FSSeekRegionResult[] = {0};
static const char *const M_FSSeekRegionResult[] = {"-initWithReturnedOffset:|q|returnedOffset", 0};
cx_class_t FSSetAttributesResult_c __asm__("OBJC_CLASS_$_FSSetAttributesResult"), FSSetAttributesResult_m __asm__("OBJC_METACLASS_$_FSSetAttributesResult");
static const char *const P_FSSetAttributesResult[] = {0};
static const char *const M_FSSetAttributesResult[] = {"-initWithAttributes:freeSpace:|oo|attributes,freeSpace", 0};
cx_class_t FSSetXattrResult_c __asm__("OBJC_CLASS_$_FSSetXattrResult"), FSSetXattrResult_m __asm__("OBJC_METACLASS_$_FSSetXattrResult");
static const char *const P_FSSetXattrResult[] = {0};
static const char *const M_FSSetXattrResult[] = {"-initWithFreeSpace:|o|freeSpace", 0};
cx_class_t FSTask_c __asm__("OBJC_CLASS_$_FSTask"), FSTask_m __asm__("OBJC_METACLASS_$_FSTask");
static const char *const P_FSTask[] = {"w-k:cancellationHandler", 0};
static const char *const M_FSTask[] = {0};
cx_class_t FSTaskOptions_c __asm__("OBJC_CLASS_$_FSTaskOptions"), FSTaskOptions_m __asm__("OBJC_METACLASS_$_FSTaskOptions");
static const char *const P_FSTaskOptions[] = {"rco:taskOptions", 0};
static const char *const M_FSTaskOptions[] = {0};
cx_class_t FSUpgradeItemResult_c __asm__("OBJC_CLASS_$_FSUpgradeItemResult"), FSUpgradeItemResult_m __asm__("OBJC_METACLASS_$_FSUpgradeItemResult");
static const char *const P_FSUpgradeItemResult[] = {0};
static const char *const M_FSUpgradeItemResult[] = {"-initWithGrantedCoherency:|q|grantedCoherency", 0};
cx_class_t FSVolumeRenameResult_c __asm__("OBJC_CLASS_$_FSVolumeRenameResult"), FSVolumeRenameResult_m __asm__("OBJC_METACLASS_$_FSVolumeRenameResult");
static const char *const P_FSVolumeRenameResult[] = {0};
static const char *const M_FSVolumeRenameResult[] = {"-initWithNewName:|o|newName", 0};
cx_class_t FSWriteFileResult_c __asm__("OBJC_CLASS_$_FSWriteFileResult"), FSWriteFileResult_m __asm__("OBJC_METACLASS_$_FSWriteFileResult");
static const char *const P_FSWriteFileResult[] = {0};
static const char *const M_FSWriteFileResult[] = {"-initWithBytesWritten:itemAttributes:freeSpace:|Qoo|actuallyWritten,attributes,freeSpace", 0};

/* ---------------------------------------------------------------- FileProvider */
cx_class_t NSFileProviderExtension_c __asm__("OBJC_CLASS_$_NSFileProviderExtension"), NSFileProviderExtension_m __asm__("OBJC_METACLASS_$_NSFileProviderExtension");
static const char *const P_NSFileProviderExtension[] = {"r-o:domain", "r-o:providerIdentifier", "r-o:documentStorageURL", 0};
static const char *const M_NSFileProviderExtension[] = {0};
cx_class_t NSFileProviderKnownFolderLocation_c __asm__("OBJC_CLASS_$_NSFileProviderKnownFolderLocation"), NSFileProviderKnownFolderLocation_m __asm__("OBJC_METACLASS_$_NSFileProviderKnownFolderLocation");
static const char *const P_NSFileProviderKnownFolderLocation[] = {0};
static const char *const M_NSFileProviderKnownFolderLocation[] = {"-initWithParentItemIdentifier:filename:|oo|parentItemIdentifier,filename", "-initWithExistingItemIdentifier:|o|existingItemIdentifier", 0};
cx_class_t NSFileProviderKnownFolderLocations_c __asm__("OBJC_CLASS_$_NSFileProviderKnownFolderLocations"), NSFileProviderKnownFolderLocations_m __asm__("OBJC_METACLASS_$_NSFileProviderKnownFolderLocations");
static const char *const P_NSFileProviderKnownFolderLocations[] = {"w-B:shouldCreateBinaryCompatibilitySymlink", "w-o:desktopLocation", "w-o:documentsLocation", 0};
static const char *const M_NSFileProviderKnownFolderLocations[] = {0};
cx_class_t NSFileProviderRequest_c __asm__("OBJC_CLASS_$_NSFileProviderRequest"), NSFileProviderRequest_m __asm__("OBJC_METACLASS_$_NSFileProviderRequest");
static const char *const P_NSFileProviderRequest[] = {"r-B:isSystemRequest", "r-B:isFileViewerRequest", "rco:requestingExecutable", 0};
static const char *const M_NSFileProviderRequest[] = {0};
cx_class_t NSFileProviderStringSearchRequest_c __asm__("OBJC_CLASS_$_NSFileProviderStringSearchRequest"), NSFileProviderStringSearchRequest_m __asm__("OBJC_METACLASS_$_NSFileProviderStringSearchRequest");
static const char *const P_NSFileProviderStringSearchRequest[] = {"r-o:query", "r-q:desiredNumberOfResults", 0};
static const char *const M_NSFileProviderStringSearchRequest[] = {0};

/* ---------------------------------------------------------------- FileProviderUI */
cx_class_t FPUIActionExtensionContext_c __asm__("OBJC_CLASS_$_FPUIActionExtensionContext"), FPUIActionExtensionContext_m __asm__("OBJC_METACLASS_$_FPUIActionExtensionContext");
static const char *const P_FPUIActionExtensionContext[] = {"rco:domainIdentifier", 0};
static const char *const M_FPUIActionExtensionContext[] = {0};
cx_class_t FPUIActionExtensionViewController_c __asm__("OBJC_CLASS_$_FPUIActionExtensionViewController"), FPUIActionExtensionViewController_m __asm__("OBJC_METACLASS_$_FPUIActionExtensionViewController");
static const char *const P_FPUIActionExtensionViewController[] = {"r-o:extensionContext", 0};
static const char *const M_FPUIActionExtensionViewController[] = {0};

/* ---------------------------------------------------------------- GLKit */
cx_class_t GLKBaseEffect_c __asm__("OBJC_CLASS_$_GLKBaseEffect"), GLKBaseEffect_m __asm__("OBJC_METACLASS_$_GLKBaseEffect");
static const char *const P_GLKBaseEffect[] = {"w-C:colorMaterialEnabled", "w-C:lightModelTwoSided", "w-C:useConstantColor", "r-o:transform", "w-q:lightingType", "r-o:material", "wco:textureOrder", "r-o:fog", "wco:label", 0};
static const char *const M_GLKBaseEffect[] = {0};
cx_class_t GLKEffectProperty_c __asm__("OBJC_CLASS_$_GLKEffectProperty"), GLKEffectProperty_m __asm__("OBJC_METACLASS_$_GLKEffectProperty");
static const char *const P_GLKEffectProperty[] = {0};
static const char *const M_GLKEffectProperty[] = {0};
cx_class_t GLKEffectPropertyFog_c __asm__("OBJC_CLASS_$_GLKEffectPropertyFog"), GLKEffectPropertyFog_m __asm__("OBJC_METACLASS_$_GLKEffectPropertyFog");
static const char *const P_GLKEffectPropertyFog[] = {"w-C:enabled", "w-i:mode", "w-f:density", "w-f:start", "w-f:end", 0};
static const char *const M_GLKEffectPropertyFog[] = {0};
cx_class_t GLKEffectPropertyLight_c __asm__("OBJC_CLASS_$_GLKEffectPropertyLight"), GLKEffectPropertyLight_m __asm__("OBJC_METACLASS_$_GLKEffectPropertyLight");
static const char *const P_GLKEffectPropertyLight[] = {"w-C:enabled", "w-f:spotExponent", "w-f:spotCutoff", "w-o:transform", 0};
static const char *const M_GLKEffectPropertyLight[] = {0};
cx_class_t GLKEffectPropertyMaterial_c __asm__("OBJC_CLASS_$_GLKEffectPropertyMaterial"), GLKEffectPropertyMaterial_m __asm__("OBJC_METACLASS_$_GLKEffectPropertyMaterial");
static const char *const P_GLKEffectPropertyMaterial[] = {"w-f:shininess", 0};
static const char *const M_GLKEffectPropertyMaterial[] = {0};
cx_class_t GLKEffectPropertyTexture_c __asm__("OBJC_CLASS_$_GLKEffectPropertyTexture"), GLKEffectPropertyTexture_m __asm__("OBJC_METACLASS_$_GLKEffectPropertyTexture");
static const char *const P_GLKEffectPropertyTexture[] = {"w-C:enabled", "w-I:name", "w-q:target", "w-q:envMode", 0};
static const char *const M_GLKEffectPropertyTexture[] = {0};
cx_class_t GLKEffectPropertyTransform_c __asm__("OBJC_CLASS_$_GLKEffectPropertyTransform"), GLKEffectPropertyTransform_m __asm__("OBJC_METACLASS_$_GLKEffectPropertyTransform");
static const char *const P_GLKEffectPropertyTransform[] = {0};
static const char *const M_GLKEffectPropertyTransform[] = {0};
cx_class_t GLKMesh_c __asm__("OBJC_CLASS_$_GLKMesh"), GLKMesh_m __asm__("OBJC_METACLASS_$_GLKMesh");
static const char *const P_GLKMesh[] = {"r-Q:vertexCount", "r-o:vertexBuffers", "r-o:vertexDescriptor", "r-o:submeshes", "r-o:name", 0};
static const char *const M_GLKMesh[] = {0};
cx_class_t GLKMeshBuffer_c __asm__("OBJC_CLASS_$_GLKMeshBuffer"), GLKMeshBuffer_m __asm__("OBJC_METACLASS_$_GLKMeshBuffer");
static const char *const P_GLKMeshBuffer[] = {"r-Q:length", "r-o:allocator", "r-I:glBufferName", "r-Q:offset", "r-o:zone", "r-Q:type", 0};
static const char *const M_GLKMeshBuffer[] = {0};
cx_class_t GLKMeshBufferAllocator_c __asm__("OBJC_CLASS_$_GLKMeshBufferAllocator"), GLKMeshBufferAllocator_m __asm__("OBJC_METACLASS_$_GLKMeshBufferAllocator");
static const char *const P_GLKMeshBufferAllocator[] = {0};
static const char *const M_GLKMeshBufferAllocator[] = {0};
cx_class_t GLKReflectionMapEffect_c __asm__("OBJC_CLASS_$_GLKReflectionMapEffect"), GLKReflectionMapEffect_m __asm__("OBJC_METACLASS_$_GLKReflectionMapEffect");
static const char *const P_GLKReflectionMapEffect[] = {"r-o:textureCubeMap", 0};
static const char *const M_GLKReflectionMapEffect[] = {0};
cx_class_t GLKSkyboxEffect_c __asm__("OBJC_CLASS_$_GLKSkyboxEffect"), GLKSkyboxEffect_m __asm__("OBJC_METACLASS_$_GLKSkyboxEffect");
static const char *const P_GLKSkyboxEffect[] = {"r-o:textureCubeMap", "r-o:transform", "wco:label", 0};
static const char *const M_GLKSkyboxEffect[] = {0};
cx_class_t GLKSubmesh_c __asm__("OBJC_CLASS_$_GLKSubmesh"), GLKSubmesh_m __asm__("OBJC_METACLASS_$_GLKSubmesh");
static const char *const P_GLKSubmesh[] = {"r-I:type", "r-I:mode", "r-o:elementBuffer", "r-o:mesh", "r-o:name", 0};
static const char *const M_GLKSubmesh[] = {0};
cx_class_t GLKTextureInfo_c __asm__("OBJC_CLASS_$_GLKTextureInfo"), GLKTextureInfo_m __asm__("OBJC_METACLASS_$_GLKTextureInfo");
static const char *const P_GLKTextureInfo[] = {"r-I:name", "r-I:target", "r-I:width", "r-I:height", "r-I:depth", "r-q:alphaState", "r-q:textureOrigin", "r-B:containsMipmaps", "r-I:mimapLevelCount", "r-I:arrayLength", 0};
static const char *const M_GLKTextureInfo[] = {0};
cx_class_t GLKTextureLoader_c __asm__("OBJC_CLASS_$_GLKTextureLoader"), GLKTextureLoader_m __asm__("OBJC_METACLASS_$_GLKTextureLoader");
static const char *const P_GLKTextureLoader[] = {0};
static const char *const M_GLKTextureLoader[] = {"-initWithSharegroup:|o|sharegroup", "-initWithShareContext:|o|context", 0};

/* ---------------------------------------------------------------- GameKit */
cx_class_t GKChallengeDefinition_c __asm__("OBJC_CLASS_$_GKChallengeDefinition"), GKChallengeDefinition_m __asm__("OBJC_METACLASS_$_GKChallengeDefinition");
static const char *const P_GKChallengeDefinition[] = {"rco:identifier", "rco:groupIdentifier", "rco:title", "rco:details", "rco:durationOptions", "r-B:isRepeatable", "r-o:leaderboard", "r-Q:releaseState", 0};
static const char *const M_GKChallengeDefinition[] = {0};
cx_class_t GKGameActivity_c __asm__("OBJC_CLASS_$_GKGameActivity"), GKGameActivity_m __asm__("OBJC_METACLASS_$_GKGameActivity");
static const char *const P_GKGameActivity[] = {"rco:identifier", "r-o:activityDefinition", "wco:properties", "r-Q:state", "rco:partyCode", "r-o:partyURL", "r-o:creationDate", "r-o:startDate", "r-o:lastResumeDate", "r-o:endDate", "r-d:duration", "rco:achievements", "rco:leaderboardScores", 0};
static const char *const M_GKGameActivity[] = {"-initWithDefinition:|o|activityDefinition", 0};
cx_class_t GKGameActivityDefinition_c __asm__("OBJC_CLASS_$_GKGameActivityDefinition"), GKGameActivityDefinition_m __asm__("OBJC_METACLASS_$_GKGameActivityDefinition");
static const char *const P_GKGameActivityDefinition[] = {"rco:identifier", "rco:groupIdentifier", "rco:title", "rco:details", "rco:defaultProperties", "r-o:fallbackURL", "r-B:supportsPartyCode", "r-o:maxPlayers", "r-o:minPlayers", "r-B:supportsUnlimitedPlayers", "r-q:playStyle", "r-Q:releaseState", 0};
static const char *const M_GKGameActivityDefinition[] = {0};

/* ---------------------------------------------------------------- GameplayKit */
cx_class_t GKRandomSource_c __asm__("OBJC_CLASS_$_GKRandomSource"), GKRandomSource_m __asm__("OBJC_METACLASS_$_GKRandomSource");
static const char *const P_GKRandomSource[] = {0};
static const char *const M_GKRandomSource[] = {"*sharedRandom||", 0};
cx_class_t GKARC4RandomSource_c __asm__("OBJC_CLASS_$_GKARC4RandomSource"), GKARC4RandomSource_m __asm__("OBJC_METACLASS_$_GKARC4RandomSource");
static const char *const P_GKARC4RandomSource[] = {"wco:seed", 0};
static const char *const M_GKARC4RandomSource[] = {"-initWithSeed:|o|seed", 0};
cx_class_t GKComponent_c __asm__("OBJC_CLASS_$_GKComponent"), GKComponent_m __asm__("OBJC_METACLASS_$_GKComponent");
static const char *const P_GKComponent[] = {"r-o:entity", 0};
static const char *const M_GKComponent[] = {0};
cx_class_t GKAgent_c __asm__("OBJC_CLASS_$_GKAgent"), GKAgent_m __asm__("OBJC_METACLASS_$_GKAgent");
static const char *const P_GKAgent[] = {"w-o:delegate", "w-o:behavior", "w-f:mass", "w-f:radius", "w-f:speed", "w-f:maxAcceleration", "w-f:maxSpeed", 0};
static const char *const M_GKAgent[] = {0};
cx_class_t GKAgent2D_c __asm__("OBJC_CLASS_$_GKAgent2D"), GKAgent2D_m __asm__("OBJC_METACLASS_$_GKAgent2D");
static const char *const P_GKAgent2D[] = {"w-f:rotation", 0};
static const char *const M_GKAgent2D[] = {0};
cx_class_t GKAgent3D_c __asm__("OBJC_CLASS_$_GKAgent3D"), GKAgent3D_m __asm__("OBJC_METACLASS_$_GKAgent3D");
static const char *const P_GKAgent3D[] = {"w-f:position", "r-f:velocity", "w-B:rightHanded", 0};
static const char *const M_GKAgent3D[] = {0};
cx_class_t GKBehavior_c __asm__("OBJC_CLASS_$_GKBehavior"), GKBehavior_m __asm__("OBJC_METACLASS_$_GKBehavior");
static const char *const P_GKBehavior[] = {"r-q:goalCount", 0};
static const char *const M_GKBehavior[] = {"+behaviorWithGoal:weight:|of|goal,weight", "+behaviorWithGoals:|o|goals", "+behaviorWithGoals:andWeights:|oo|goals,weights", "+behaviorWithWeightedGoals:|o|weightedGoals", 0};
cx_class_t GKBillowNoiseSource_c __asm__("OBJC_CLASS_$_GKBillowNoiseSource"), GKBillowNoiseSource_m __asm__("OBJC_METACLASS_$_GKBillowNoiseSource");
static const char *const P_GKBillowNoiseSource[] = {"w-d:persistence", 0};
static const char *const M_GKBillowNoiseSource[] = {"+billowNoiseSourceWithFrequency:octaveCount:persistence:lacunarity:seed:|dqddi|frequency,octaveCount,persistence,lacunarity,seed", "-initWithFrequency:octaveCount:persistence:lacunarity:seed:|dqddi|frequency,octaveCount,persistence,lacunarity,seed", 0};
cx_class_t GKCheckerboardNoiseSource_c __asm__("OBJC_CLASS_$_GKCheckerboardNoiseSource"), GKCheckerboardNoiseSource_m __asm__("OBJC_METACLASS_$_GKCheckerboardNoiseSource");
static const char *const P_GKCheckerboardNoiseSource[] = {"w-d:squareSize", 0};
static const char *const M_GKCheckerboardNoiseSource[] = {"+checkerboardNoiseWithSquareSize:|d|squareSize", "-initWithSquareSize:|d|squareSize", 0};
cx_class_t GKObstacle_c __asm__("OBJC_CLASS_$_GKObstacle"), GKObstacle_m __asm__("OBJC_METACLASS_$_GKObstacle");
static const char *const P_GKObstacle[] = {0};
static const char *const M_GKObstacle[] = {0};
cx_class_t GKCircleObstacle_c __asm__("OBJC_CLASS_$_GKCircleObstacle"), GKCircleObstacle_m __asm__("OBJC_METACLASS_$_GKCircleObstacle");
static const char *const P_GKCircleObstacle[] = {"w-f:radius", 0};
static const char *const M_GKCircleObstacle[] = {"+obstacleWithRadius:|f|radius", "-initWithRadius:|f|radius", 0};
cx_class_t GKComponentSystem_c __asm__("OBJC_CLASS_$_GKComponentSystem"), GKComponentSystem_m __asm__("OBJC_METACLASS_$_GKComponentSystem");
static const char *const P_GKComponentSystem[] = {"r-o:componentClass", "r-o:components", 0};
static const char *const M_GKComponentSystem[] = {"-initWithComponentClass:|o|cls", 0};
cx_class_t GKCompositeBehavior_c __asm__("OBJC_CLASS_$_GKCompositeBehavior"), GKCompositeBehavior_m __asm__("OBJC_METACLASS_$_GKCompositeBehavior");
static const char *const P_GKCompositeBehavior[] = {"r-q:behaviorCount", 0};
static const char *const M_GKCompositeBehavior[] = {"+behaviorWithBehaviors:|o|behaviors", "+behaviorWithBehaviors:andWeights:|oo|behaviors,weights", 0};
cx_class_t GKConstantNoiseSource_c __asm__("OBJC_CLASS_$_GKConstantNoiseSource"), GKConstantNoiseSource_m __asm__("OBJC_METACLASS_$_GKConstantNoiseSource");
static const char *const P_GKConstantNoiseSource[] = {"w-d:value", 0};
static const char *const M_GKConstantNoiseSource[] = {"+constantNoiseWithValue:|d|value", "-initWithValue:|d|value", 0};
cx_class_t GKCylindersNoiseSource_c __asm__("OBJC_CLASS_$_GKCylindersNoiseSource"), GKCylindersNoiseSource_m __asm__("OBJC_METACLASS_$_GKCylindersNoiseSource");
static const char *const P_GKCylindersNoiseSource[] = {"w-d:frequency", 0};
static const char *const M_GKCylindersNoiseSource[] = {"+cylindersNoiseWithFrequency:|d|frequency", "-initWithFrequency:|d|frequency", 0};
cx_class_t GKDecisionNode_c __asm__("OBJC_CLASS_$_GKDecisionNode"), GKDecisionNode_m __asm__("OBJC_METACLASS_$_GKDecisionNode");
static const char *const P_GKDecisionNode[] = {0};
static const char *const M_GKDecisionNode[] = {0};
cx_class_t GKDecisionTree_c __asm__("OBJC_CLASS_$_GKDecisionTree"), GKDecisionTree_m __asm__("OBJC_METACLASS_$_GKDecisionTree");
static const char *const P_GKDecisionTree[] = {"r-o:rootNode", "wco:randomSource", 0};
static const char *const M_GKDecisionTree[] = {"-initWithAttribute:|o|attribute", "-initWithExamples:actions:attributes:|ooo|examples,actions,attributes", "-initWithURL:error:|oo|url,error", 0};
cx_class_t GKEntity_c __asm__("OBJC_CLASS_$_GKEntity"), GKEntity_m __asm__("OBJC_METACLASS_$_GKEntity");
static const char *const P_GKEntity[] = {"r-o:components", 0};
static const char *const M_GKEntity[] = {"+entity||", 0};
cx_class_t GKRandomDistribution_c __asm__("OBJC_CLASS_$_GKRandomDistribution"), GKRandomDistribution_m __asm__("OBJC_METACLASS_$_GKRandomDistribution");
static const char *const P_GKRandomDistribution[] = {"r-q:lowestValue", "r-q:highestValue", "r-Q:numberOfPossibleOutcomes", 0};
static const char *const M_GKRandomDistribution[] = {"-initWithRandomSource:lowestValue:highestValue:|oqq|source,lowestInclusive,highestInclusive", "+distributionWithLowestValue:highestValue:|qq|lowestInclusive,highestInclusive", "+distributionForDieWithSideCount:|q|sideCount", "+d6||", "+d20||", 0};
cx_class_t GKGaussianDistribution_c __asm__("OBJC_CLASS_$_GKGaussianDistribution"), GKGaussianDistribution_m __asm__("OBJC_METACLASS_$_GKGaussianDistribution");
static const char *const P_GKGaussianDistribution[] = {"r-f:mean", "r-f:deviation", 0};
static const char *const M_GKGaussianDistribution[] = {"-initWithRandomSource:lowestValue:highestValue:|oqq|source,lowestInclusive,highestInclusive", "-initWithRandomSource:mean:deviation:|off|source,mean,deviation", 0};
cx_class_t GKGoal_c __asm__("OBJC_CLASS_$_GKGoal"), GKGoal_m __asm__("OBJC_METACLASS_$_GKGoal");
static const char *const P_GKGoal[] = {0};
static const char *const M_GKGoal[] = {"+goalToSeekAgent:|o|agent", "+goalToFleeAgent:|o|agent", "+goalToAvoidObstacles:maxPredictionTime:|od|obstacles,maxPredictionTime", "+goalToAvoidAgents:maxPredictionTime:|od|agents,maxPredictionTime", "+goalToSeparateFromAgents:maxDistance:maxAngle:|off|agents,maxDistance,maxAngle", "+goalToAlignWithAgents:maxDistance:maxAngle:|off|agents,maxDistance,maxAngle", "+goalToCohereWithAgents:maxDistance:maxAngle:|off|agents,maxDistance,maxAngle", "+goalToReachTargetSpeed:|f|targetSpeed", "+goalToWander:|f|speed", "+goalToInterceptAgent:maxPredictionTime:|od|target,maxPredictionTime", "+goalToFollowPath:maxPredictionTime:forward:|odB|path,maxPredictionTime,forward", "+goalToStayOnPath:maxPredictionTime:|od|path,maxPredictionTime", 0};
cx_class_t GKGraph_c __asm__("OBJC_CLASS_$_GKGraph"), GKGraph_m __asm__("OBJC_METACLASS_$_GKGraph");
static const char *const P_GKGraph[] = {"r-o:nodes", 0};
static const char *const M_GKGraph[] = {"+graphWithNodes:|o|nodes", "-initWithNodes:|o|nodes", 0};
cx_class_t GKGraphNode_c __asm__("OBJC_CLASS_$_GKGraphNode"), GKGraphNode_m __asm__("OBJC_METACLASS_$_GKGraphNode");
static const char *const P_GKGraphNode[] = {"r-o:connectedNodes", 0};
static const char *const M_GKGraphNode[] = {0};
cx_class_t GKGraphNode2D_c __asm__("OBJC_CLASS_$_GKGraphNode2D"), GKGraphNode2D_m __asm__("OBJC_METACLASS_$_GKGraphNode2D");
static const char *const P_GKGraphNode2D[] = {0};
static const char *const M_GKGraphNode2D[] = {0};
cx_class_t GKGraphNode3D_c __asm__("OBJC_CLASS_$_GKGraphNode3D"), GKGraphNode3D_m __asm__("OBJC_METACLASS_$_GKGraphNode3D");
static const char *const P_GKGraphNode3D[] = {"w-f:position", 0};
static const char *const M_GKGraphNode3D[] = {"+nodeWithPoint:|f|point", "-initWithPoint:|f|point", 0};
cx_class_t GKGridGraph_c __asm__("OBJC_CLASS_$_GKGridGraph"), GKGridGraph_m __asm__("OBJC_METACLASS_$_GKGridGraph");
static const char *const P_GKGridGraph[] = {"r-Q:gridWidth", "r-Q:gridHeight", "r-B:diagonalsAllowed", 0};
static const char *const M_GKGridGraph[] = {0};
cx_class_t GKGridGraphNode_c __asm__("OBJC_CLASS_$_GKGridGraphNode"), GKGridGraphNode_m __asm__("OBJC_METACLASS_$_GKGridGraphNode");
static const char *const P_GKGridGraphNode[] = {0};
static const char *const M_GKGridGraphNode[] = {0};
cx_class_t GKLinearCongruentialRandomSource_c __asm__("OBJC_CLASS_$_GKLinearCongruentialRandomSource"), GKLinearCongruentialRandomSource_m __asm__("OBJC_METACLASS_$_GKLinearCongruentialRandomSource");
static const char *const P_GKLinearCongruentialRandomSource[] = {"w-Q:seed", 0};
static const char *const M_GKLinearCongruentialRandomSource[] = {"-initWithSeed:|Q|seed", 0};
cx_class_t GKMersenneTwisterRandomSource_c __asm__("OBJC_CLASS_$_GKMersenneTwisterRandomSource"), GKMersenneTwisterRandomSource_m __asm__("OBJC_METACLASS_$_GKMersenneTwisterRandomSource");
static const char *const P_GKMersenneTwisterRandomSource[] = {"w-Q:seed", 0};
static const char *const M_GKMersenneTwisterRandomSource[] = {"-initWithSeed:|Q|seed", 0};
cx_class_t GKMeshGraph_c __asm__("OBJC_CLASS_$_GKMeshGraph"), GKMeshGraph_m __asm__("OBJC_METACLASS_$_GKMeshGraph");
static const char *const P_GKMeshGraph[] = {"r-o:obstacles", "r-f:bufferRadius", "w-Q:triangulationMode", "r-Q:triangleCount", 0};
static const char *const M_GKMeshGraph[] = {0};
cx_class_t GKMinmaxStrategist_c __asm__("OBJC_CLASS_$_GKMinmaxStrategist"), GKMinmaxStrategist_m __asm__("OBJC_METACLASS_$_GKMinmaxStrategist");
static const char *const P_GKMinmaxStrategist[] = {"w-q:maxLookAheadDepth", 0};
static const char *const M_GKMinmaxStrategist[] = {0};
cx_class_t GKMonteCarloStrategist_c __asm__("OBJC_CLASS_$_GKMonteCarloStrategist"), GKMonteCarloStrategist_m __asm__("OBJC_METACLASS_$_GKMonteCarloStrategist");
static const char *const P_GKMonteCarloStrategist[] = {"w-Q:budget", "w-Q:explorationParameter", 0};
static const char *const M_GKMonteCarloStrategist[] = {0};
cx_class_t GKRule_c __asm__("OBJC_CLASS_$_GKRule"), GKRule_m __asm__("OBJC_METACLASS_$_GKRule");
static const char *const P_GKRule[] = {"w-q:salience", 0};
static const char *const M_GKRule[] = {"+ruleWithPredicate:assertingFact:grade:|oof|predicate,fact,grade", "+ruleWithPredicate:retractingFact:grade:|oof|predicate,fact,grade", "+ruleWithBlockPredicate:action:|kk|predicate,action", 0};
cx_class_t GKNSPredicateRule_c __asm__("OBJC_CLASS_$_GKNSPredicateRule"), GKNSPredicateRule_m __asm__("OBJC_METACLASS_$_GKNSPredicateRule");
static const char *const P_GKNSPredicateRule[] = {"r-o:predicate", 0};
static const char *const M_GKNSPredicateRule[] = {"-initWithPredicate:|o|predicate", 0};
cx_class_t GKObstacleGraph_c __asm__("OBJC_CLASS_$_GKObstacleGraph"), GKObstacleGraph_m __asm__("OBJC_METACLASS_$_GKObstacleGraph");
static const char *const P_GKObstacleGraph[] = {"r-o:obstacles", "r-f:bufferRadius", 0};
static const char *const M_GKObstacleGraph[] = {"+graphWithObstacles:bufferRadius:|of|obstacles,bufferRadius", "-initWithObstacles:bufferRadius:|of|obstacles,bufferRadius", "+graphWithObstacles:bufferRadius:nodeClass:|ofo|obstacles,bufferRadius,nodeClass", "-initWithObstacles:bufferRadius:nodeClass:|ofo|obstacles,bufferRadius,nodeClass", 0};
cx_class_t GKOctree_c __asm__("OBJC_CLASS_$_GKOctree"), GKOctree_m __asm__("OBJC_METACLASS_$_GKOctree");
static const char *const P_GKOctree[] = {0};
static const char *const M_GKOctree[] = {0};
cx_class_t GKOctreeNode_c __asm__("OBJC_CLASS_$_GKOctreeNode"), GKOctreeNode_m __asm__("OBJC_METACLASS_$_GKOctreeNode");
static const char *const P_GKOctreeNode[] = {0};
static const char *const M_GKOctreeNode[] = {0};
cx_class_t GKPath_c __asm__("OBJC_CLASS_$_GKPath"), GKPath_m __asm__("OBJC_METACLASS_$_GKPath");
static const char *const P_GKPath[] = {"w-f:radius", "r-Q:numPoints", "w-B:cyclical:isCyclical", 0};
static const char *const M_GKPath[] = {"+pathWithGraphNodes:radius:|of|graphNodes,radius", "-initWithGraphNodes:radius:|of|graphNodes,radius", 0};
cx_class_t GKPolygonObstacle_c __asm__("OBJC_CLASS_$_GKPolygonObstacle"), GKPolygonObstacle_m __asm__("OBJC_METACLASS_$_GKPolygonObstacle");
static const char *const P_GKPolygonObstacle[] = {"r-Q:vertexCount", 0};
static const char *const M_GKPolygonObstacle[] = {0};
cx_class_t GKQuadtree_c __asm__("OBJC_CLASS_$_GKQuadtree"), GKQuadtree_m __asm__("OBJC_METACLASS_$_GKQuadtree");
static const char *const P_GKQuadtree[] = {0};
static const char *const M_GKQuadtree[] = {0};
cx_class_t GKQuadtreeNode_c __asm__("OBJC_CLASS_$_GKQuadtreeNode"), GKQuadtreeNode_m __asm__("OBJC_METACLASS_$_GKQuadtreeNode");
static const char *const P_GKQuadtreeNode[] = {0};
static const char *const M_GKQuadtreeNode[] = {0};
cx_class_t GKRTree_c __asm__("OBJC_CLASS_$_GKRTree"), GKRTree_m __asm__("OBJC_METACLASS_$_GKRTree");
static const char *const P_GKRTree[] = {"w-Q:queryReserve", 0};
static const char *const M_GKRTree[] = {"+treeWithMaxNumberOfChildren:|Q|maxNumberOfChildren", "-initWithMaxNumberOfChildren:|Q|maxNumberOfChildren", 0};
cx_class_t GKRidgedNoiseSource_c __asm__("OBJC_CLASS_$_GKRidgedNoiseSource"), GKRidgedNoiseSource_m __asm__("OBJC_METACLASS_$_GKRidgedNoiseSource");
static const char *const P_GKRidgedNoiseSource[] = {0};
static const char *const M_GKRidgedNoiseSource[] = {"+ridgedNoiseSourceWithFrequency:octaveCount:lacunarity:seed:|dqdi|frequency,octaveCount,lacunarity,seed", "-initWithFrequency:octaveCount:lacunarity:seed:|dqdi|frequency,octaveCount,lacunarity,seed", 0};
cx_class_t GKRuleSystem_c __asm__("OBJC_CLASS_$_GKRuleSystem"), GKRuleSystem_m __asm__("OBJC_METACLASS_$_GKRuleSystem");
static const char *const P_GKRuleSystem[] = {"r-o:state", "r-o:rules", "r-o:agenda", "r-o:executed", "r-o:facts", 0};
static const char *const M_GKRuleSystem[] = {0};
cx_class_t GKSCNNodeComponent_c __asm__("OBJC_CLASS_$_GKSCNNodeComponent"), GKSCNNodeComponent_m __asm__("OBJC_METACLASS_$_GKSCNNodeComponent");
static const char *const P_GKSCNNodeComponent[] = {"r-o:node", 0};
static const char *const M_GKSCNNodeComponent[] = {"+componentWithNode:|o|node", "-initWithNode:|o|node", 0};
cx_class_t GKSKNodeComponent_c __asm__("OBJC_CLASS_$_GKSKNodeComponent"), GKSKNodeComponent_m __asm__("OBJC_METACLASS_$_GKSKNodeComponent");
static const char *const P_GKSKNodeComponent[] = {"w-o:node", 0};
static const char *const M_GKSKNodeComponent[] = {"+componentWithNode:|o|node", "-initWithNode:|o|node", 0};
cx_class_t GKScene_c __asm__("OBJC_CLASS_$_GKScene"), GKScene_m __asm__("OBJC_METACLASS_$_GKScene");
static const char *const P_GKScene[] = {"r-o:entities", "w-o:rootNode", "r-o:graphs", 0};
static const char *const M_GKScene[] = {"+sceneWithFileNamed:|o|filename", "+sceneWithFileNamed:rootNode:|oo|filename,rootNode", 0};
cx_class_t GKShuffledDistribution_c __asm__("OBJC_CLASS_$_GKShuffledDistribution"), GKShuffledDistribution_m __asm__("OBJC_METACLASS_$_GKShuffledDistribution");
static const char *const P_GKShuffledDistribution[] = {0};
static const char *const M_GKShuffledDistribution[] = {0};
cx_class_t GKSphereObstacle_c __asm__("OBJC_CLASS_$_GKSphereObstacle"), GKSphereObstacle_m __asm__("OBJC_METACLASS_$_GKSphereObstacle");
static const char *const P_GKSphereObstacle[] = {"w-f:radius", "w-f:position", 0};
static const char *const M_GKSphereObstacle[] = {"+obstacleWithRadius:|f|radius", "-initWithRadius:|f|radius", 0};
cx_class_t GKSpheresNoiseSource_c __asm__("OBJC_CLASS_$_GKSpheresNoiseSource"), GKSpheresNoiseSource_m __asm__("OBJC_METACLASS_$_GKSpheresNoiseSource");
static const char *const P_GKSpheresNoiseSource[] = {"w-d:frequency", 0};
static const char *const M_GKSpheresNoiseSource[] = {"+spheresNoiseWithFrequency:|d|frequency", "-initWithFrequency:|d|frequency", 0};
cx_class_t GKState_c __asm__("OBJC_CLASS_$_GKState"), GKState_m __asm__("OBJC_METACLASS_$_GKState");
static const char *const P_GKState[] = {"r-o:stateMachine", 0};
static const char *const M_GKState[] = {"+state||", 0};
cx_class_t GKStateMachine_c __asm__("OBJC_CLASS_$_GKStateMachine"), GKStateMachine_m __asm__("OBJC_METACLASS_$_GKStateMachine");
static const char *const P_GKStateMachine[] = {"r-o:currentState", 0};
static const char *const M_GKStateMachine[] = {"+stateMachineWithStates:|o|states", "-initWithStates:|o|states", 0};
cx_class_t GKVoronoiNoiseSource_c __asm__("OBJC_CLASS_$_GKVoronoiNoiseSource"), GKVoronoiNoiseSource_m __asm__("OBJC_METACLASS_$_GKVoronoiNoiseSource");
static const char *const P_GKVoronoiNoiseSource[] = {"w-d:frequency", "w-d:displacement", "w-B:distanceEnabled:isDistanceEnabled", "w-i:seed", 0};
static const char *const M_GKVoronoiNoiseSource[] = {"+voronoiNoiseWithFrequency:displacement:distanceEnabled:seed:|ddBi|frequency,displacement,distanceEnabled,seed", "-initWithFrequency:displacement:distanceEnabled:seed:|ddBi|frequency,displacement,distanceEnabled,seed", 0};

/* ---------------------------------------------------------------- IOUSBHost */
cx_class_t IOUSBHostCIControllerStateMachine_c __asm__("OBJC_CLASS_$_IOUSBHostCIControllerStateMachine"), IOUSBHostCIControllerStateMachine_m __asm__("OBJC_METACLASS_$_IOUSBHostCIControllerStateMachine");
static const char *const P_IOUSBHostCIControllerStateMachine[] = {"r-o:controllerInterface", 0};
static const char *const M_IOUSBHostCIControllerStateMachine[] = {0};
cx_class_t IOUSBHostCIPortStateMachine_c __asm__("OBJC_CLASS_$_IOUSBHostCIPortStateMachine"), IOUSBHostCIPortStateMachine_m __asm__("OBJC_METACLASS_$_IOUSBHostCIPortStateMachine");
static const char *const P_IOUSBHostCIPortStateMachine[] = {"r-Q:portNumber", "r-I:portStatus", "r-o:controllerInterface", "w-B:powered", "w-B:connected", "w-B:overcurrent", 0};
static const char *const M_IOUSBHostCIPortStateMachine[] = {0};
cx_class_t IOUSBHostIOSource_c __asm__("OBJC_CLASS_$_IOUSBHostIOSource"), IOUSBHostIOSource_m __asm__("OBJC_METACLASS_$_IOUSBHostIOSource");
static const char *const P_IOUSBHostIOSource[] = {"r-o:hostInterface", "r-Q:deviceAddress", "r-Q:endpointAddress", 0};
static const char *const M_IOUSBHostIOSource[] = {0};
cx_class_t IOUSBHostPipe_c __asm__("OBJC_CLASS_$_IOUSBHostPipe"), IOUSBHostPipe_m __asm__("OBJC_METACLASS_$_IOUSBHostPipe");
static const char *const P_IOUSBHostPipe[] = {"r-o:originalDescriptors", "r-o:descriptors", "r-d:idleTimeout", 0};
static const char *const M_IOUSBHostPipe[] = {0};
cx_class_t IOUSBHostStream_c __asm__("OBJC_CLASS_$_IOUSBHostStream"), IOUSBHostStream_m __asm__("OBJC_METACLASS_$_IOUSBHostStream");
static const char *const P_IOUSBHostStream[] = {"r-o:hostPipe", "r-Q:streamID", 0};
static const char *const M_IOUSBHostStream[] = {0};

/* ---------------------------------------------------------------- IdentityLookup */
cx_class_t ILClassificationRequest_c __asm__("OBJC_CLASS_$_ILClassificationRequest"), ILClassificationRequest_m __asm__("OBJC_METACLASS_$_ILClassificationRequest");
static const char *const P_ILClassificationRequest[] = {0};
static const char *const M_ILClassificationRequest[] = {0};
cx_class_t ILCallClassificationRequest_c __asm__("OBJC_CLASS_$_ILCallClassificationRequest"), ILCallClassificationRequest_m __asm__("OBJC_METACLASS_$_ILCallClassificationRequest");
static const char *const P_ILCallClassificationRequest[] = {"rco:callCommunications", 0};
static const char *const M_ILCallClassificationRequest[] = {0};
cx_class_t ILCommunication_c __asm__("OBJC_CLASS_$_ILCommunication"), ILCommunication_m __asm__("OBJC_METACLASS_$_ILCommunication");
static const char *const P_ILCommunication[] = {"rco:sender", "rco:dateReceived", 0};
static const char *const M_ILCommunication[] = {0};
cx_class_t ILCallCommunication_c __asm__("OBJC_CLASS_$_ILCallCommunication"), ILCallCommunication_m __asm__("OBJC_METACLASS_$_ILCallCommunication");
static const char *const P_ILCallCommunication[] = {0};
static const char *const M_ILCallCommunication[] = {0};
cx_class_t ILClassificationResponse_c __asm__("OBJC_CLASS_$_ILClassificationResponse"), ILClassificationResponse_m __asm__("OBJC_METACLASS_$_ILClassificationResponse");
static const char *const P_ILClassificationResponse[] = {"r-q:action", "wco:userString", "wco:userInfo", 0};
static const char *const M_ILClassificationResponse[] = {"-initWithClassificationAction:|q|action", 0};
cx_class_t ILMessageClassificationRequest_c __asm__("OBJC_CLASS_$_ILMessageClassificationRequest"), ILMessageClassificationRequest_m __asm__("OBJC_METACLASS_$_ILMessageClassificationRequest");
static const char *const P_ILMessageClassificationRequest[] = {"rco:messageCommunications", 0};
static const char *const M_ILMessageClassificationRequest[] = {0};
cx_class_t ILMessageCommunication_c __asm__("OBJC_CLASS_$_ILMessageCommunication"), ILMessageCommunication_m __asm__("OBJC_METACLASS_$_ILMessageCommunication");
static const char *const P_ILMessageCommunication[] = {"rco:messageBody", 0};
static const char *const M_ILMessageCommunication[] = {0};
cx_class_t ILMessageFilterCapabilitiesQueryRequest_c __asm__("OBJC_CLASS_$_ILMessageFilterCapabilitiesQueryRequest"), ILMessageFilterCapabilitiesQueryRequest_m __asm__("OBJC_METACLASS_$_ILMessageFilterCapabilitiesQueryRequest");
static const char *const P_ILMessageFilterCapabilitiesQueryRequest[] = {0};
static const char *const M_ILMessageFilterCapabilitiesQueryRequest[] = {0};
cx_class_t ILMessageFilterCapabilitiesQueryResponse_c __asm__("OBJC_CLASS_$_ILMessageFilterCapabilitiesQueryResponse"), ILMessageFilterCapabilitiesQueryResponse_m __asm__("OBJC_METACLASS_$_ILMessageFilterCapabilitiesQueryResponse");
static const char *const P_ILMessageFilterCapabilitiesQueryResponse[] = {"wco:transactionalSubActions", "wco:promotionalSubActions", 0};
static const char *const M_ILMessageFilterCapabilitiesQueryResponse[] = {0};
cx_class_t ILMessageFilterExtension_c __asm__("OBJC_CLASS_$_ILMessageFilterExtension"), ILMessageFilterExtension_m __asm__("OBJC_METACLASS_$_ILMessageFilterExtension");
static const char *const P_ILMessageFilterExtension[] = {0};
static const char *const M_ILMessageFilterExtension[] = {0};
cx_class_t ILMessageFilterExtensionContext_c __asm__("OBJC_CLASS_$_ILMessageFilterExtensionContext"), ILMessageFilterExtensionContext_m __asm__("OBJC_METACLASS_$_ILMessageFilterExtensionContext");
static const char *const P_ILMessageFilterExtensionContext[] = {0};
static const char *const M_ILMessageFilterExtensionContext[] = {0};
cx_class_t ILMessageFilterQueryRequest_c __asm__("OBJC_CLASS_$_ILMessageFilterQueryRequest"), ILMessageFilterQueryRequest_m __asm__("OBJC_METACLASS_$_ILMessageFilterQueryRequest");
static const char *const P_ILMessageFilterQueryRequest[] = {"r-o:sender", "r-o:messageBody", "r-o:receiverISOCountryCode", 0};
static const char *const M_ILMessageFilterQueryRequest[] = {0};
cx_class_t ILMessageFilterQueryResponse_c __asm__("OBJC_CLASS_$_ILMessageFilterQueryResponse"), ILMessageFilterQueryResponse_m __asm__("OBJC_METACLASS_$_ILMessageFilterQueryResponse");
static const char *const P_ILMessageFilterQueryResponse[] = {"w-q:action", "w-q:subAction", 0};
static const char *const M_ILMessageFilterQueryResponse[] = {0};
cx_class_t ILNetworkResponse_c __asm__("OBJC_CLASS_$_ILNetworkResponse"), ILNetworkResponse_m __asm__("OBJC_METACLASS_$_ILNetworkResponse");
static const char *const P_ILNetworkResponse[] = {"r-o:urlResponse", "r-o:data", 0};
static const char *const M_ILNetworkResponse[] = {0};

/* ---------------------------------------------------------------- LinkPresentation */
cx_class_t LPLinkView_c __asm__("OBJC_CLASS_$_LPLinkView"), LPLinkView_m __asm__("OBJC_METACLASS_$_LPLinkView");
static const char *const P_LPLinkView[] = {"wco:metadata", 0};
static const char *const M_LPLinkView[] = {"-initWithURL:|o|URL", "-initWithMetadata:|o|metadata", 0};

/* ---------------------------------------------------------------- LinkSecurity */
cx_class_t LSLinkSecurityManager_c __asm__("OBJC_CLASS_$_LSLinkSecurityManager"), LSLinkSecurityManager_m __asm__("OBJC_METACLASS_$_LSLinkSecurityManager");
static const char *const P_LSLinkSecurityManager[] = {"r-B:hasFlaggedURLs", 0};
static const char *const M_LSLinkSecurityManager[] = {0};

/* ---------------------------------------------------------------- LocalAuthentication */
cx_class_t LADomainState_c __asm__("OBJC_CLASS_$_LADomainState"), LADomainState_m __asm__("OBJC_METACLASS_$_LADomainState");
static const char *const P_LADomainState[] = {"r-o:biometry", "r-o:companion", "r-o:stateHash", 0};
static const char *const M_LADomainState[] = {0};
cx_class_t LADomainStateBiometry_c __asm__("OBJC_CLASS_$_LADomainStateBiometry"), LADomainStateBiometry_m __asm__("OBJC_METACLASS_$_LADomainStateBiometry");
static const char *const P_LADomainStateBiometry[] = {"r-q:biometryType", "r-o:stateHash", 0};
static const char *const M_LADomainStateBiometry[] = {0};
cx_class_t LADomainStateCompanion_c __asm__("OBJC_CLASS_$_LADomainStateCompanion"), LADomainStateCompanion_m __asm__("OBJC_METACLASS_$_LADomainStateCompanion");
static const char *const P_LADomainStateCompanion[] = {"r-o:availableCompanionTypes", "r-o:stateHash", 0};
static const char *const M_LADomainStateCompanion[] = {0};
cx_class_t LAEnvironment_c __asm__("OBJC_CLASS_$_LAEnvironment"), LAEnvironment_m __asm__("OBJC_METACLASS_$_LAEnvironment");
static const char *const P_LAEnvironment[] = {"r-o:state", 0};
static const char *const M_LAEnvironment[] = {0};
cx_class_t LAEnvironmentMechanism_c __asm__("OBJC_CLASS_$_LAEnvironmentMechanism"), LAEnvironmentMechanism_m __asm__("OBJC_METACLASS_$_LAEnvironmentMechanism");
static const char *const P_LAEnvironmentMechanism[] = {"r-B:isUsable", "r-o:localizedName", "r-o:iconSystemName", 0};
static const char *const M_LAEnvironmentMechanism[] = {0};
cx_class_t LAEnvironmentMechanismBiometry_c __asm__("OBJC_CLASS_$_LAEnvironmentMechanismBiometry"), LAEnvironmentMechanismBiometry_m __asm__("OBJC_METACLASS_$_LAEnvironmentMechanismBiometry");
static const char *const P_LAEnvironmentMechanismBiometry[] = {"r-q:biometryType", "r-B:isEnrolled", "r-B:isLockedOut", "r-o:stateHash", "r-B:builtInSensorInaccessible", 0};
static const char *const M_LAEnvironmentMechanismBiometry[] = {0};
cx_class_t LAEnvironmentMechanismCompanion_c __asm__("OBJC_CLASS_$_LAEnvironmentMechanismCompanion"), LAEnvironmentMechanismCompanion_m __asm__("OBJC_METACLASS_$_LAEnvironmentMechanismCompanion");
static const char *const P_LAEnvironmentMechanismCompanion[] = {"r-q:type", "r-o:stateHash", 0};
static const char *const M_LAEnvironmentMechanismCompanion[] = {0};
cx_class_t LAEnvironmentMechanismUserPassword_c __asm__("OBJC_CLASS_$_LAEnvironmentMechanismUserPassword"), LAEnvironmentMechanismUserPassword_m __asm__("OBJC_METACLASS_$_LAEnvironmentMechanismUserPassword");
static const char *const P_LAEnvironmentMechanismUserPassword[] = {"r-B:isSet", 0};
static const char *const M_LAEnvironmentMechanismUserPassword[] = {0};
cx_class_t LAEnvironmentState_c __asm__("OBJC_CLASS_$_LAEnvironmentState"), LAEnvironmentState_m __asm__("OBJC_METACLASS_$_LAEnvironmentState");
static const char *const P_LAEnvironmentState[] = {"r-o:biometry", "r-o:userPassword", "r-o:companions", "r-o:allMechanisms", 0};
static const char *const M_LAEnvironmentState[] = {0};
cx_class_t LAPersistedRight_c __asm__("OBJC_CLASS_$_LAPersistedRight"), LAPersistedRight_m __asm__("OBJC_METACLASS_$_LAPersistedRight");
static const char *const P_LAPersistedRight[] = {"r-o:key", "r-o:secret", 0};
static const char *const M_LAPersistedRight[] = {0};
cx_class_t LAPrivateKey_c __asm__("OBJC_CLASS_$_LAPrivateKey"), LAPrivateKey_m __asm__("OBJC_METACLASS_$_LAPrivateKey");
static const char *const P_LAPrivateKey[] = {"r-o:publicKey", 0};
static const char *const M_LAPrivateKey[] = {0};
cx_class_t LAPublicKey_c __asm__("OBJC_CLASS_$_LAPublicKey"), LAPublicKey_m __asm__("OBJC_METACLASS_$_LAPublicKey");
static const char *const P_LAPublicKey[] = {0};
static const char *const M_LAPublicKey[] = {0};
cx_class_t LARightStore_c __asm__("OBJC_CLASS_$_LARightStore"), LARightStore_m __asm__("OBJC_METACLASS_$_LARightStore");
static const char *const P_LARightStore[] = {0};
static const char *const M_LARightStore[] = {0};
cx_class_t LASecret_c __asm__("OBJC_CLASS_$_LASecret"), LASecret_m __asm__("OBJC_METACLASS_$_LASecret");
static const char *const P_LASecret[] = {0};
static const char *const M_LASecret[] = {0};

/* ---------------------------------------------------------------- MLCompute */
cx_class_t MLCActivationDescriptor_c __asm__("OBJC_CLASS_$_MLCActivationDescriptor"), MLCActivationDescriptor_m __asm__("OBJC_METACLASS_$_MLCActivationDescriptor");
static const char *const P_MLCActivationDescriptor[] = {"r-q:activationType", "r-f:a", "r-f:b", "r-f:c", 0};
static const char *const M_MLCActivationDescriptor[] = {"+descriptorWithType:|q|activationType", "+descriptorWithType:a:|qf|activationType,a", "+descriptorWithType:a:b:|qff|activationType,a,b", "+descriptorWithType:a:b:c:|qfff|activationType,a,b,c", 0};
cx_class_t MLCLayer_c __asm__("OBJC_CLASS_$_MLCLayer"), MLCLayer_m __asm__("OBJC_METACLASS_$_MLCLayer");
static const char *const P_MLCLayer[] = {"r-Q:layerID", "wco:label", "w-B:isDebuggingEnabled", "r-q:deviceType", 0};
static const char *const M_MLCLayer[] = {0};
cx_class_t MLCActivationLayer_c __asm__("OBJC_CLASS_$_MLCActivationLayer"), MLCActivationLayer_m __asm__("OBJC_METACLASS_$_MLCActivationLayer");
static const char *const P_MLCActivationLayer[] = {"rco:descriptor", 0};
static const char *const M_MLCActivationLayer[] = {"+layerWithDescriptor:|o|descriptor", "+leakyReLULayerWithNegativeSlope:|f|negativeSlope", "+linearLayerWithScale:bias:|ff|scale,bias", "+softPlusLayerWithBeta:|f|beta", "+eluLayerWithA:|f|a", "+relunLayerWithA:b:|ff|a,b", "+celuLayerWithA:|f|a", "+hardShrinkLayerWithA:|f|a", "+softShrinkLayerWithA:|f|a", "+thresholdLayerWithThreshold:replacement:|ff|threshold,replacement", "+clampLayerWithMinValue:maxValue:|ff|minValue,maxValue", 0};
cx_class_t MLCOptimizer_c __asm__("OBJC_CLASS_$_MLCOptimizer"), MLCOptimizer_m __asm__("OBJC_METACLASS_$_MLCOptimizer");
static const char *const P_MLCOptimizer[] = {"w-f:learningRate", "r-f:gradientRescale", "w-B:appliesGradientClipping", "r-f:gradientClipMax", "r-f:gradientClipMin", "r-f:regularizationScale", "r-q:regularizationType", "r-q:gradientClippingType", "r-f:maximumClippingNorm", "r-f:customGlobalNorm", 0};
static const char *const M_MLCOptimizer[] = {0};
cx_class_t MLCAdamOptimizer_c __asm__("OBJC_CLASS_$_MLCAdamOptimizer"), MLCAdamOptimizer_m __asm__("OBJC_METACLASS_$_MLCAdamOptimizer");
static const char *const P_MLCAdamOptimizer[] = {"r-f:beta1", "r-f:beta2", "r-f:epsilon", "r-B:usesAMSGrad", "r-Q:timeStep", 0};
static const char *const M_MLCAdamOptimizer[] = {"+optimizerWithDescriptor:|o|optimizerDescriptor", "+optimizerWithDescriptor:beta1:beta2:epsilon:timeStep:|offfQ|optimizerDescriptor,beta1,beta2,epsilon,timeStep", "+optimizerWithDescriptor:beta1:beta2:epsilon:usesAMSGrad:timeStep:|offfBQ|optimizerDescriptor,beta1,beta2,epsilon,usesAMSGrad,timeStep", 0};
cx_class_t MLCAdamWOptimizer_c __asm__("OBJC_CLASS_$_MLCAdamWOptimizer"), MLCAdamWOptimizer_m __asm__("OBJC_METACLASS_$_MLCAdamWOptimizer");
static const char *const P_MLCAdamWOptimizer[] = {"r-f:beta1", "r-f:beta2", "r-f:epsilon", "r-B:usesAMSGrad", "r-Q:timeStep", 0};
static const char *const M_MLCAdamWOptimizer[] = {"+optimizerWithDescriptor:|o|optimizerDescriptor", "+optimizerWithDescriptor:beta1:beta2:epsilon:usesAMSGrad:timeStep:|offfBQ|optimizerDescriptor,beta1,beta2,epsilon,usesAMSGrad,timeStep", 0};
cx_class_t MLCArithmeticLayer_c __asm__("OBJC_CLASS_$_MLCArithmeticLayer"), MLCArithmeticLayer_m __asm__("OBJC_METACLASS_$_MLCArithmeticLayer");
static const char *const P_MLCArithmeticLayer[] = {"r-q:operation", 0};
static const char *const M_MLCArithmeticLayer[] = {"+layerWithOperation:|q|operation", 0};
cx_class_t MLCBatchNormalizationLayer_c __asm__("OBJC_CLASS_$_MLCBatchNormalizationLayer"), MLCBatchNormalizationLayer_m __asm__("OBJC_METACLASS_$_MLCBatchNormalizationLayer");
static const char *const P_MLCBatchNormalizationLayer[] = {"r-Q:featureChannelCount", "r-o:mean", "r-o:variance", "r-o:beta", "r-o:gamma", "r-o:betaParameter", "r-o:gammaParameter", "r-f:varianceEpsilon", "r-f:momentum", 0};
static const char *const M_MLCBatchNormalizationLayer[] = {0};
cx_class_t MLCComparisonLayer_c __asm__("OBJC_CLASS_$_MLCComparisonLayer"), MLCComparisonLayer_m __asm__("OBJC_METACLASS_$_MLCComparisonLayer");
static const char *const P_MLCComparisonLayer[] = {"r-q:operation", 0};
static const char *const M_MLCComparisonLayer[] = {"+layerWithOperation:|q|operation", 0};
cx_class_t MLCConcatenationLayer_c __asm__("OBJC_CLASS_$_MLCConcatenationLayer"), MLCConcatenationLayer_m __asm__("OBJC_METACLASS_$_MLCConcatenationLayer");
static const char *const P_MLCConcatenationLayer[] = {"r-Q:dimension", 0};
static const char *const M_MLCConcatenationLayer[] = {"+layer||", "+layerWithDimension:|Q|dimension", 0};
cx_class_t MLCConvolutionDescriptor_c __asm__("OBJC_CLASS_$_MLCConvolutionDescriptor"), MLCConvolutionDescriptor_m __asm__("OBJC_METACLASS_$_MLCConvolutionDescriptor");
static const char *const P_MLCConvolutionDescriptor[] = {"r-q:convolutionType", "r-Q:kernelWidth", "r-Q:kernelHeight", "r-Q:inputFeatureChannelCount", "r-Q:outputFeatureChannelCount", "r-Q:strideInX", "r-Q:strideInY", "r-Q:dilationRateInX", "r-Q:dilationRateInY", "r-Q:groupCount", "r-q:paddingPolicy", "r-Q:paddingSizeInX", "r-Q:paddingSizeInY", "r-B:isConvolutionTranspose", "r-B:usesDepthwiseConvolution", 0};
static const char *const M_MLCConvolutionDescriptor[] = {"+descriptorWithKernelWidth:kernelHeight:inputFeatureChannelCount:outputFeatureChannelCount:|QQQQ|kernelWidth,kernelHeight,inputFeatureChannelCount,outputFeatureChannelCount", "+convolutionTransposeDescriptorWithKernelWidth:kernelHeight:inputFeatureChannelCount:outputFeatureChannelCount:|QQQQ|kernelWidth,kernelHeight,inputFeatureChannelCount,outputFeatureChannelCount", "+depthwiseConvolutionDescriptorWithKernelWidth:kernelHeight:inputFeatureChannelCount:channelMultiplier:|QQQQ|kernelWidth,kernelHeight,inputFeatureChannelCount,channelMultiplier", 0};
cx_class_t MLCConvolutionLayer_c __asm__("OBJC_CLASS_$_MLCConvolutionLayer"), MLCConvolutionLayer_m __asm__("OBJC_METACLASS_$_MLCConvolutionLayer");
static const char *const P_MLCConvolutionLayer[] = {"rco:descriptor", "r-o:weights", "r-o:biases", "r-o:weightsParameter", "r-o:biasesParameter", 0};
static const char *const M_MLCConvolutionLayer[] = {"+layerWithWeights:biases:descriptor:|ooo|weights,biases,descriptor", 0};
cx_class_t MLCDevice_c __asm__("OBJC_CLASS_$_MLCDevice"), MLCDevice_m __asm__("OBJC_METACLASS_$_MLCDevice");
static const char *const P_MLCDevice[] = {"r-q:type", "r-q:actualDeviceType", "r-o:gpuDevices", 0};
static const char *const M_MLCDevice[] = {"+cpuDevice||", "+gpuDevice||", "+aneDevice||", "+deviceWithType:|q|type", "+deviceWithType:selectsMultipleComputeDevices:|qB|type,selectsMultipleComputeDevices", "+deviceWithGPUDevices:|o|gpus", 0};
cx_class_t MLCDropoutLayer_c __asm__("OBJC_CLASS_$_MLCDropoutLayer"), MLCDropoutLayer_m __asm__("OBJC_METACLASS_$_MLCDropoutLayer");
static const char *const P_MLCDropoutLayer[] = {"r-f:rate", "r-Q:seed", 0};
static const char *const M_MLCDropoutLayer[] = {"+layerWithRate:seed:|fQ|rate,seed", 0};
cx_class_t MLCEmbeddingDescriptor_c __asm__("OBJC_CLASS_$_MLCEmbeddingDescriptor"), MLCEmbeddingDescriptor_m __asm__("OBJC_METACLASS_$_MLCEmbeddingDescriptor");
static const char *const P_MLCEmbeddingDescriptor[] = {"r-o:embeddingCount", "r-o:embeddingDimension", "r-o:paddingIndex", "r-o:maximumNorm", "r-o:pNorm", "r-B:scalesGradientByFrequency", 0};
static const char *const M_MLCEmbeddingDescriptor[] = {"+descriptorWithEmbeddingCount:embeddingDimension:|oo|embeddingCount,embeddingDimension", 0};
cx_class_t MLCEmbeddingLayer_c __asm__("OBJC_CLASS_$_MLCEmbeddingLayer"), MLCEmbeddingLayer_m __asm__("OBJC_METACLASS_$_MLCEmbeddingLayer");
static const char *const P_MLCEmbeddingLayer[] = {"rco:descriptor", "r-o:weights", "r-o:weightsParameter", 0};
static const char *const M_MLCEmbeddingLayer[] = {"+layerWithDescriptor:weights:|oo|descriptor,weights", 0};
cx_class_t MLCFullyConnectedLayer_c __asm__("OBJC_CLASS_$_MLCFullyConnectedLayer"), MLCFullyConnectedLayer_m __asm__("OBJC_METACLASS_$_MLCFullyConnectedLayer");
static const char *const P_MLCFullyConnectedLayer[] = {"rco:descriptor", "r-o:weights", "r-o:biases", "r-o:weightsParameter", "r-o:biasesParameter", 0};
static const char *const M_MLCFullyConnectedLayer[] = {"+layerWithWeights:biases:descriptor:|ooo|weights,biases,descriptor", 0};
cx_class_t MLCGatherLayer_c __asm__("OBJC_CLASS_$_MLCGatherLayer"), MLCGatherLayer_m __asm__("OBJC_METACLASS_$_MLCGatherLayer");
static const char *const P_MLCGatherLayer[] = {"r-Q:dimension", 0};
static const char *const M_MLCGatherLayer[] = {"+layerWithDimension:|Q|dimension", 0};
cx_class_t MLCGramMatrixLayer_c __asm__("OBJC_CLASS_$_MLCGramMatrixLayer"), MLCGramMatrixLayer_m __asm__("OBJC_METACLASS_$_MLCGramMatrixLayer");
static const char *const P_MLCGramMatrixLayer[] = {"r-f:scale", 0};
static const char *const M_MLCGramMatrixLayer[] = {"+layerWithScale:|f|scale", 0};
cx_class_t MLCGraph_c __asm__("OBJC_CLASS_$_MLCGraph"), MLCGraph_m __asm__("OBJC_METACLASS_$_MLCGraph");
static const char *const P_MLCGraph[] = {"r-o:device", "r-o:layers", "r-o:summarizedDOTDescription", 0};
static const char *const M_MLCGraph[] = {"+graph||", 0};
cx_class_t MLCGroupNormalizationLayer_c __asm__("OBJC_CLASS_$_MLCGroupNormalizationLayer"), MLCGroupNormalizationLayer_m __asm__("OBJC_METACLASS_$_MLCGroupNormalizationLayer");
static const char *const P_MLCGroupNormalizationLayer[] = {"r-Q:featureChannelCount", "r-Q:groupCount", "r-o:beta", "r-o:gamma", "r-o:betaParameter", "r-o:gammaParameter", "r-f:varianceEpsilon", 0};
static const char *const M_MLCGroupNormalizationLayer[] = {"+layerWithFeatureChannelCount:groupCount:beta:gamma:varianceEpsilon:|QQoof|featureChannelCount,groupCount,beta,gamma,varianceEpsilon", 0};
cx_class_t MLCInferenceGraph_c __asm__("OBJC_CLASS_$_MLCInferenceGraph"), MLCInferenceGraph_m __asm__("OBJC_METACLASS_$_MLCInferenceGraph");
static const char *const P_MLCInferenceGraph[] = {"r-Q:deviceMemorySize", 0};
static const char *const M_MLCInferenceGraph[] = {"+graphWithGraphObjects:|o|graphObjects", 0};
cx_class_t MLCInstanceNormalizationLayer_c __asm__("OBJC_CLASS_$_MLCInstanceNormalizationLayer"), MLCInstanceNormalizationLayer_m __asm__("OBJC_METACLASS_$_MLCInstanceNormalizationLayer");
static const char *const P_MLCInstanceNormalizationLayer[] = {"r-Q:featureChannelCount", "r-o:mean", "r-o:variance", "r-o:beta", "r-o:gamma", "r-o:betaParameter", "r-o:gammaParameter", "r-f:varianceEpsilon", "r-f:momentum", 0};
static const char *const M_MLCInstanceNormalizationLayer[] = {"+layerWithFeatureChannelCount:beta:gamma:varianceEpsilon:|Qoof|featureChannelCount,beta,gamma,varianceEpsilon", "+layerWithFeatureChannelCount:beta:gamma:varianceEpsilon:momentum:|Qooff|featureChannelCount,beta,gamma,varianceEpsilon,momentum", 0};
cx_class_t MLCLSTMDescriptor_c __asm__("OBJC_CLASS_$_MLCLSTMDescriptor"), MLCLSTMDescriptor_m __asm__("OBJC_METACLASS_$_MLCLSTMDescriptor");
static const char *const P_MLCLSTMDescriptor[] = {"r-Q:inputSize", "r-Q:hiddenSize", "r-Q:layerCount", "r-B:usesBiases", "r-B:batchFirst", "r-B:isBidirectional", "r-B:returnsSequences", "r-f:dropout", "r-Q:resultMode", 0};
static const char *const M_MLCLSTMDescriptor[] = {"+descriptorWithInputSize:hiddenSize:layerCount:|QQQ|inputSize,hiddenSize,layerCount", 0};
cx_class_t MLCLSTMLayer_c __asm__("OBJC_CLASS_$_MLCLSTMLayer"), MLCLSTMLayer_m __asm__("OBJC_METACLASS_$_MLCLSTMLayer");
static const char *const P_MLCLSTMLayer[] = {"rco:descriptor", "rco:gateActivations", "rco:outputResultActivation", "r-o:inputWeights", "r-o:hiddenWeights", "r-o:peepholeWeights", "r-o:biases", "r-o:inputWeightsParameters", "r-o:hiddenWeightsParameters", "r-o:peepholeWeightsParameters", "r-o:biasesParameters", 0};
static const char *const M_MLCLSTMLayer[] = {"+layerWithDescriptor:inputWeights:hiddenWeights:biases:|oooo|descriptor,inputWeights,hiddenWeights,biases", 0};
cx_class_t MLCLayerNormalizationLayer_c __asm__("OBJC_CLASS_$_MLCLayerNormalizationLayer"), MLCLayerNormalizationLayer_m __asm__("OBJC_METACLASS_$_MLCLayerNormalizationLayer");
static const char *const P_MLCLayerNormalizationLayer[] = {"rco:normalizedShape", "r-o:beta", "r-o:gamma", "r-o:betaParameter", "r-o:gammaParameter", "r-f:varianceEpsilon", 0};
static const char *const M_MLCLayerNormalizationLayer[] = {"+layerWithNormalizedShape:beta:gamma:varianceEpsilon:|ooof|normalizedShape,beta,gamma,varianceEpsilon", 0};
cx_class_t MLCLossDescriptor_c __asm__("OBJC_CLASS_$_MLCLossDescriptor"), MLCLossDescriptor_m __asm__("OBJC_METACLASS_$_MLCLossDescriptor");
static const char *const P_MLCLossDescriptor[] = {"r-q:lossType", "r-q:reductionType", "r-f:weight", "r-f:labelSmoothing", "r-Q:classCount", "r-f:epsilon", "r-f:delta", 0};
static const char *const M_MLCLossDescriptor[] = {"+descriptorWithType:reductionType:|qq|lossType,reductionType", "+descriptorWithType:reductionType:weight:|qqf|lossType,reductionType,weight", "+descriptorWithType:reductionType:weight:labelSmoothing:classCount:|qqffQ|lossType,reductionType,weight,labelSmoothing,classCount", "+descriptorWithType:reductionType:weight:labelSmoothing:classCount:epsilon:delta:|qqffQff|lossType,reductionType,weight,labelSmoothing,classCount,epsilon,delta", 0};
cx_class_t MLCLossLayer_c __asm__("OBJC_CLASS_$_MLCLossLayer"), MLCLossLayer_m __asm__("OBJC_METACLASS_$_MLCLossLayer");
static const char *const P_MLCLossLayer[] = {"rco:descriptor", "r-o:weights", 0};
static const char *const M_MLCLossLayer[] = {"+layerWithDescriptor:|o|lossDescriptor", "+layerWithDescriptor:weights:|oo|lossDescriptor,weights", "+softmaxCrossEntropyLossWithReductionType:labelSmoothing:classCount:weight:|qfQf|reductionType,labelSmoothing,classCount,weight", "+softmaxCrossEntropyLossWithReductionType:labelSmoothing:classCount:weights:|qfQo|reductionType,labelSmoothing,classCount,weights", "+categoricalCrossEntropyLossWithReductionType:labelSmoothing:classCount:weight:|qfQf|reductionType,labelSmoothing,classCount,weight", "+categoricalCrossEntropyLossWithReductionType:labelSmoothing:classCount:weights:|qfQo|reductionType,labelSmoothing,classCount,weights", "+sigmoidCrossEntropyLossWithReductionType:labelSmoothing:weight:|qff|reductionType,labelSmoothing,weight", "+sigmoidCrossEntropyLossWithReductionType:labelSmoothing:weights:|qfo|reductionType,labelSmoothing,weights", "+logLossWithReductionType:epsilon:weight:|qff|reductionType,epsilon,weight", "+logLossWithReductionType:epsilon:weights:|qfo|reductionType,epsilon,weights", "+huberLossWithReductionType:delta:weight:|qff|reductionType,delta,weight", "+huberLossWithReductionType:delta:weights:|qfo|reductionType,delta,weights", "+meanAbsoluteErrorLossWithReductionType:weight:|qf|reductionType,weight", "+meanAbsoluteErrorLossWithReductionType:weights:|qo|reductionType,weights", "+meanSquaredErrorLossWithReductionType:weight:|qf|reductionType,weight", "+meanSquaredErrorLossWithReductionType:weights:|qo|reductionType,weights", "+hingeLossWithReductionType:weight:|qf|reductionType,weight", "+hingeLossWithReductionType:weights:|qo|reductionType,weights", "+cosineDistanceLossWithReductionType:weight:|qf|reductionType,weight", "+cosineDistanceLossWithReductionType:weights:|qo|reductionType,weights", 0};
cx_class_t MLCMatMulDescriptor_c __asm__("OBJC_CLASS_$_MLCMatMulDescriptor"), MLCMatMulDescriptor_m __asm__("OBJC_METACLASS_$_MLCMatMulDescriptor");
static const char *const P_MLCMatMulDescriptor[] = {"r-f:alpha", "r-B:transposesX", "r-B:transposesY", 0};
static const char *const M_MLCMatMulDescriptor[] = {"+descriptorWithAlpha:transposesX:transposesY:|fBB|alpha,transposesX,transposesY", "+descriptor||", 0};
cx_class_t MLCMatMulLayer_c __asm__("OBJC_CLASS_$_MLCMatMulLayer"), MLCMatMulLayer_m __asm__("OBJC_METACLASS_$_MLCMatMulLayer");
static const char *const P_MLCMatMulLayer[] = {"rco:descriptor", 0};
static const char *const M_MLCMatMulLayer[] = {"+layerWithDescriptor:|o|descriptor", 0};
cx_class_t MLCMultiheadAttentionDescriptor_c __asm__("OBJC_CLASS_$_MLCMultiheadAttentionDescriptor"), MLCMultiheadAttentionDescriptor_m __asm__("OBJC_METACLASS_$_MLCMultiheadAttentionDescriptor");
static const char *const P_MLCMultiheadAttentionDescriptor[] = {"r-Q:modelDimension", "r-Q:keyDimension", "r-Q:valueDimension", "r-Q:headCount", "r-f:dropout", "r-B:hasBiases", "r-B:hasAttentionBiases", "r-B:addsZeroAttention", 0};
static const char *const M_MLCMultiheadAttentionDescriptor[] = {"+descriptorWithModelDimension:headCount:|QQ|modelDimension,headCount", 0};
cx_class_t MLCMultiheadAttentionLayer_c __asm__("OBJC_CLASS_$_MLCMultiheadAttentionLayer"), MLCMultiheadAttentionLayer_m __asm__("OBJC_METACLASS_$_MLCMultiheadAttentionLayer");
static const char *const P_MLCMultiheadAttentionLayer[] = {"rco:descriptor", "r-o:weights", "r-o:biases", "r-o:attentionBiases", "r-o:weightsParameters", "r-o:biasesParameters", 0};
static const char *const M_MLCMultiheadAttentionLayer[] = {"+layerWithDescriptor:weights:biases:attentionBiases:|oooo|descriptor,weights,biases,attentionBiases", 0};
cx_class_t MLCOptimizerDescriptor_c __asm__("OBJC_CLASS_$_MLCOptimizerDescriptor"), MLCOptimizerDescriptor_m __asm__("OBJC_METACLASS_$_MLCOptimizerDescriptor");
static const char *const P_MLCOptimizerDescriptor[] = {"r-f:learningRate", "r-f:gradientRescale", "r-B:appliesGradientClipping", "r-f:gradientClipMax", "r-f:gradientClipMin", "r-f:regularizationScale", "r-q:regularizationType", "r-q:gradientClippingType", "r-f:maximumClippingNorm", "r-f:customGlobalNorm", 0};
static const char *const M_MLCOptimizerDescriptor[] = {"+descriptorWithLearningRate:gradientRescale:regularizationType:regularizationScale:|ffqf|learningRate,gradientRescale,regularizationType,regularizationScale", "+descriptorWithLearningRate:gradientRescale:appliesGradientClipping:gradientClipMax:gradientClipMin:regularizationType:regularizationScale:|ffBffqf|learningRate,gradientRescale,appliesGradientClipping,gradientClipMax,gradientClipMin,regularizationType,regularizationScale", "+descriptorWithLearningRate:gradientRescale:appliesGradientClipping:gradientClippingType:gradientClipMax:gradientClipMin:maximumClippingNorm:customGlobalNorm:regularizationType:regularizationScale:|ffBqffffqf|learningRate,gradientRescale,appliesGradientClipping,gradientClippingType,gradientClipMax,gradientClipMin,maximumClippingNorm,customGlobalNorm,regularizationType,regularizationScale", 0};
cx_class_t MLCPaddingLayer_c __asm__("OBJC_CLASS_$_MLCPaddingLayer"), MLCPaddingLayer_m __asm__("OBJC_METACLASS_$_MLCPaddingLayer");
static const char *const P_MLCPaddingLayer[] = {"r-q:paddingType", "r-Q:paddingLeft", "r-Q:paddingRight", "r-Q:paddingTop", "r-Q:paddingBottom", "r-f:constantValue", 0};
static const char *const M_MLCPaddingLayer[] = {"+layerWithReflectionPadding:|o|padding", "+layerWithSymmetricPadding:|o|padding", "+layerWithZeroPadding:|o|padding", "+layerWithConstantPadding:constantValue:|of|padding,constantValue", 0};
cx_class_t MLCPlatform_c __asm__("OBJC_CLASS_$_MLCPlatform"), MLCPlatform_m __asm__("OBJC_METACLASS_$_MLCPlatform");
static const char *const P_MLCPlatform[] = {0};
static const char *const M_MLCPlatform[] = {0};
cx_class_t MLCPoolingDescriptor_c __asm__("OBJC_CLASS_$_MLCPoolingDescriptor"), MLCPoolingDescriptor_m __asm__("OBJC_METACLASS_$_MLCPoolingDescriptor");
static const char *const P_MLCPoolingDescriptor[] = {"r-q:poolingType", "r-Q:kernelWidth", "r-Q:kernelHeight", "r-Q:strideInX", "r-Q:strideInY", "r-Q:dilationRateInX", "r-Q:dilationRateInY", "r-q:paddingPolicy", "r-Q:paddingSizeInX", "r-Q:paddingSizeInY", "r-B:countIncludesPadding", 0};
static const char *const M_MLCPoolingDescriptor[] = {"+poolingDescriptorWithType:kernelSize:stride:|qQQ|poolingType,kernelSize,stride", "+maxPoolingDescriptorWithKernelSizes:strides:paddingPolicy:paddingSizes:|ooqo|kernelSizes,strides,paddingPolicy,paddingSizes", "+l2NormPoolingDescriptorWithKernelSizes:strides:paddingPolicy:paddingSizes:|ooqo|kernelSizes,strides,paddingPolicy,paddingSizes", 0};
cx_class_t MLCPoolingLayer_c __asm__("OBJC_CLASS_$_MLCPoolingLayer"), MLCPoolingLayer_m __asm__("OBJC_METACLASS_$_MLCPoolingLayer");
static const char *const P_MLCPoolingLayer[] = {"rco:descriptor", 0};
static const char *const M_MLCPoolingLayer[] = {"+layerWithDescriptor:|o|descriptor", 0};
cx_class_t MLCRMSPropOptimizer_c __asm__("OBJC_CLASS_$_MLCRMSPropOptimizer"), MLCRMSPropOptimizer_m __asm__("OBJC_METACLASS_$_MLCRMSPropOptimizer");
static const char *const P_MLCRMSPropOptimizer[] = {"r-f:momentumScale", "r-f:alpha", "r-f:epsilon", "r-B:isCentered", 0};
static const char *const M_MLCRMSPropOptimizer[] = {"+optimizerWithDescriptor:|o|optimizerDescriptor", "+optimizerWithDescriptor:momentumScale:alpha:epsilon:isCentered:|offfB|optimizerDescriptor,momentumScale,alpha,epsilon,isCentered", 0};
cx_class_t MLCReductionLayer_c __asm__("OBJC_CLASS_$_MLCReductionLayer"), MLCReductionLayer_m __asm__("OBJC_METACLASS_$_MLCReductionLayer");
static const char *const P_MLCReductionLayer[] = {"r-q:reductionType", "r-Q:dimension", "r-o:dimensions", 0};
static const char *const M_MLCReductionLayer[] = {"+layerWithReductionType:dimension:|qQ|reductionType,dimension", "+layerWithReductionType:dimensions:|qo|reductionType,dimensions", 0};
cx_class_t MLCReshapeLayer_c __asm__("OBJC_CLASS_$_MLCReshapeLayer"), MLCReshapeLayer_m __asm__("OBJC_METACLASS_$_MLCReshapeLayer");
static const char *const P_MLCReshapeLayer[] = {"rco:shape", 0};
static const char *const M_MLCReshapeLayer[] = {"+layerWithShape:|o|shape", 0};
cx_class_t MLCSGDOptimizer_c __asm__("OBJC_CLASS_$_MLCSGDOptimizer"), MLCSGDOptimizer_m __asm__("OBJC_METACLASS_$_MLCSGDOptimizer");
static const char *const P_MLCSGDOptimizer[] = {"r-f:momentumScale", "r-B:usesNesterovMomentum", 0};
static const char *const M_MLCSGDOptimizer[] = {"+optimizerWithDescriptor:|o|optimizerDescriptor", "+optimizerWithDescriptor:momentumScale:usesNesterovMomentum:|ofB|optimizerDescriptor,momentumScale,usesNesterovMomentum", 0};
cx_class_t MLCScatterLayer_c __asm__("OBJC_CLASS_$_MLCScatterLayer"), MLCScatterLayer_m __asm__("OBJC_METACLASS_$_MLCScatterLayer");
static const char *const P_MLCScatterLayer[] = {"r-Q:dimension", "r-q:reductionType", 0};
static const char *const M_MLCScatterLayer[] = {"+layerWithDimension:reductionType:|Qq|dimension,reductionType", 0};
cx_class_t MLCSelectionLayer_c __asm__("OBJC_CLASS_$_MLCSelectionLayer"), MLCSelectionLayer_m __asm__("OBJC_METACLASS_$_MLCSelectionLayer");
static const char *const P_MLCSelectionLayer[] = {0};
static const char *const M_MLCSelectionLayer[] = {"+layer||", 0};
cx_class_t MLCSliceLayer_c __asm__("OBJC_CLASS_$_MLCSliceLayer"), MLCSliceLayer_m __asm__("OBJC_METACLASS_$_MLCSliceLayer");
static const char *const P_MLCSliceLayer[] = {"rco:start", "rco:end", "rco:stride", 0};
static const char *const M_MLCSliceLayer[] = {"+sliceLayerWithStart:end:stride:|ooo|start,end,stride", 0};
cx_class_t MLCSoftmaxLayer_c __asm__("OBJC_CLASS_$_MLCSoftmaxLayer"), MLCSoftmaxLayer_m __asm__("OBJC_METACLASS_$_MLCSoftmaxLayer");
static const char *const P_MLCSoftmaxLayer[] = {"r-q:operation", "r-Q:dimension", 0};
static const char *const M_MLCSoftmaxLayer[] = {"+layerWithOperation:|q|operation", "+layerWithOperation:dimension:|qQ|operation,dimension", 0};
cx_class_t MLCSplitLayer_c __asm__("OBJC_CLASS_$_MLCSplitLayer"), MLCSplitLayer_m __asm__("OBJC_METACLASS_$_MLCSplitLayer");
static const char *const P_MLCSplitLayer[] = {"r-Q:dimension", "r-Q:splitCount", "rco:splitSectionLengths", 0};
static const char *const M_MLCSplitLayer[] = {"+layerWithSplitCount:dimension:|QQ|splitCount,dimension", "+layerWithSplitSectionLengths:dimension:|oQ|splitSectionLengths,dimension", 0};
cx_class_t MLCTensor_c __asm__("OBJC_CLASS_$_MLCTensor"), MLCTensor_m __asm__("OBJC_METACLASS_$_MLCTensor");
static const char *const P_MLCTensor[] = {"r-Q:tensorID", "rco:descriptor", "r-o:data", "wco:label", "r-o:device", "rco:optimizerData", "rco:optimizerDeviceData", "r-B:hasValidNumerics", 0};
static const char *const M_MLCTensor[] = {"+tensorWithDescriptor:|o|tensorDescriptor", "+tensorWithDescriptor:randomInitializerType:|oq|tensorDescriptor,randomInitializerType", "+tensorWithDescriptor:fillWithData:|oo|tensorDescriptor,fillData", "+tensorWithDescriptor:data:|oo|tensorDescriptor,data", "+tensorWithShape:|o|shape", "+tensorWithShape:randomInitializerType:|oq|shape,randomInitializerType", "+tensorWithShape:randomInitializerType:dataType:|oqq|shape,randomInitializerType,dataType", "+tensorWithShape:dataType:|oq|shape,dataType", "+tensorWithShape:data:dataType:|ooq|shape,data,dataType", "+tensorWithShape:fillWithData:dataType:|ooq|shape,fillData,dataType", "+tensorWithWidth:height:featureChannelCount:batchSize:|QQQQ|width,height,featureChannelCount,batchSize", "+tensorWithSequenceLength:featureChannelCount:batchSize:|QQQ|sequenceLength,featureChannelCount,batchSize", "+tensorWithSequenceLength:featureChannelCount:batchSize:randomInitializerType:|QQQq|sequenceLength,featureChannelCount,batchSize,randomInitializerType", "+tensorWithSequenceLength:featureChannelCount:batchSize:data:|QQQo|sequenceLength,featureChannelCount,batchSize,data", 0};
cx_class_t MLCTensorData_c __asm__("OBJC_CLASS_$_MLCTensorData"), MLCTensorData_m __asm__("OBJC_METACLASS_$_MLCTensorData");
static const char *const P_MLCTensorData[] = {"r-Q:length", 0};
static const char *const M_MLCTensorData[] = {0};
cx_class_t MLCTensorDescriptor_c __asm__("OBJC_CLASS_$_MLCTensorDescriptor"), MLCTensorDescriptor_m __asm__("OBJC_METACLASS_$_MLCTensorDescriptor");
static const char *const P_MLCTensorDescriptor[] = {"r-q:dataType", "r-Q:dimensionCount", "rco:shape", "rco:stride", "r-Q:tensorAllocationSizeInBytes", "rco:sequenceLengths", "r-B:sortedSequences", "rco:batchSizePerSequenceStep", 0};
static const char *const M_MLCTensorDescriptor[] = {"+descriptorWithShape:dataType:|oq|shape,dataType", "+descriptorWithShape:sequenceLengths:sortedSequences:dataType:|ooBq|shape,sequenceLengths,sortedSequences,dataType", "+descriptorWithWidth:height:featureChannelCount:batchSize:|QQQQ|width,height,featureChannels,batchSize", "+convolutionWeightsDescriptorWithInputFeatureChannelCount:outputFeatureChannelCount:dataType:|QQq|inputFeatureChannelCount,outputFeatureChannelCount,dataType", "+convolutionBiasesDescriptorWithFeatureChannelCount:dataType:|Qq|featureChannelCount,dataType", 0};
cx_class_t MLCTensorOptimizerDeviceData_c __asm__("OBJC_CLASS_$_MLCTensorOptimizerDeviceData"), MLCTensorOptimizerDeviceData_m __asm__("OBJC_METACLASS_$_MLCTensorOptimizerDeviceData");
static const char *const P_MLCTensorOptimizerDeviceData[] = {0};
static const char *const M_MLCTensorOptimizerDeviceData[] = {0};
cx_class_t MLCTensorParameter_c __asm__("OBJC_CLASS_$_MLCTensorParameter"), MLCTensorParameter_m __asm__("OBJC_METACLASS_$_MLCTensorParameter");
static const char *const P_MLCTensorParameter[] = {"r-o:tensor", "w-B:isUpdatable", 0};
static const char *const M_MLCTensorParameter[] = {"+parameterWithTensor:|o|tensor", "+parameterWithTensor:optimizerData:|oo|tensor,optimizerData", 0};
cx_class_t MLCTrainingGraph_c __asm__("OBJC_CLASS_$_MLCTrainingGraph"), MLCTrainingGraph_m __asm__("OBJC_METACLASS_$_MLCTrainingGraph");
static const char *const P_MLCTrainingGraph[] = {"r-o:optimizer", "r-Q:deviceMemorySize", 0};
static const char *const M_MLCTrainingGraph[] = {"+graphWithGraphObjects:lossLayer:optimizer:|ooo|graphObjects,lossLayer,optimizer", 0};
cx_class_t MLCTransposeLayer_c __asm__("OBJC_CLASS_$_MLCTransposeLayer"), MLCTransposeLayer_m __asm__("OBJC_METACLASS_$_MLCTransposeLayer");
static const char *const P_MLCTransposeLayer[] = {"rco:dimensions", 0};
static const char *const M_MLCTransposeLayer[] = {"+layerWithDimensions:|o|dimensions", 0};
cx_class_t MLCUpsampleLayer_c __asm__("OBJC_CLASS_$_MLCUpsampleLayer"), MLCUpsampleLayer_m __asm__("OBJC_METACLASS_$_MLCUpsampleLayer");
static const char *const P_MLCUpsampleLayer[] = {"rco:shape", "r-q:sampleMode", "r-B:alignsCorners", 0};
static const char *const M_MLCUpsampleLayer[] = {"+layerWithShape:|o|shape", "+layerWithShape:sampleMode:alignsCorners:|oqB|shape,sampleMode,alignsCorners", 0};
cx_class_t MLCYOLOLossDescriptor_c __asm__("OBJC_CLASS_$_MLCYOLOLossDescriptor"), MLCYOLOLossDescriptor_m __asm__("OBJC_METACLASS_$_MLCYOLOLossDescriptor");
static const char *const P_MLCYOLOLossDescriptor[] = {"r-Q:anchorBoxCount", "rco:anchorBoxes", "w-B:shouldRescore", "w-f:scaleSpatialPositionLoss", "w-f:scaleSpatialSizeLoss", "w-f:scaleNoObjectConfidenceLoss", "w-f:scaleObjectConfidenceLoss", "w-f:scaleClassLoss", "w-f:minimumIOUForObjectPresence", "w-f:maximumIOUForObjectAbsence", 0};
static const char *const M_MLCYOLOLossDescriptor[] = {"+descriptorWithAnchorBoxes:anchorBoxCount:|oQ|anchorBoxes,anchorBoxCount", 0};
cx_class_t MLCYOLOLossLayer_c __asm__("OBJC_CLASS_$_MLCYOLOLossLayer"), MLCYOLOLossLayer_m __asm__("OBJC_METACLASS_$_MLCYOLOLossLayer");
static const char *const P_MLCYOLOLossLayer[] = {"rco:yoloLossDescriptor", 0};
static const char *const M_MLCYOLOLossLayer[] = {"+layerWithDescriptor:|o|lossDescriptor", 0};

/* ---------------------------------------------------------------- MPSCore */
cx_class_t MPSCommandBuffer_c __asm__("OBJC_CLASS_$_MPSCommandBuffer"), MPSCommandBuffer_m __asm__("OBJC_METACLASS_$_MPSCommandBuffer");
static const char *const P_MPSCommandBuffer[] = {"r-o:commandBuffer", "r-o:rootCommandBuffer", "w-o:predicate", "w-o:heapProvider", 0};
static const char *const M_MPSCommandBuffer[] = {"+commandBufferWithCommandBuffer:|o|commandBuffer", "+commandBufferFromCommandQueue:|o|commandQueue", "-initWithCommandBuffer:|o|commandBuffer", 0};
cx_class_t MPSKeyedUnarchiver_c __asm__("OBJC_CLASS_$_MPSKeyedUnarchiver"), MPSKeyedUnarchiver_m __asm__("OBJC_METACLASS_$_MPSKeyedUnarchiver");
static const char *const P_MPSKeyedUnarchiver[] = {0};
static const char *const M_MPSKeyedUnarchiver[] = {"-initForReadingWithData:|o|data", "-initWithDevice:|o|device", "-initForReadingWithData:device:|oo|data,device", 0};
cx_class_t MPSMatrix_c __asm__("OBJC_CLASS_$_MPSMatrix"), MPSMatrix_m __asm__("OBJC_METACLASS_$_MPSMatrix");
static const char *const P_MPSMatrix[] = {"r-o:device", "r-Q:rows", "r-Q:columns", "r-Q:matrices", "r-Q:dataType", "r-Q:rowBytes", "r-Q:matrixBytes", "r-Q:offset", "r-o:data", 0};
static const char *const M_MPSMatrix[] = {"-initWithBuffer:descriptor:|oo|buffer,descriptor", "-initWithBuffer:offset:descriptor:|oQo|buffer,offset,descriptor", "-initWithDevice:descriptor:|oo|device,descriptor", 0};
cx_class_t MPSMatrixDescriptor_c __asm__("OBJC_CLASS_$_MPSMatrixDescriptor"), MPSMatrixDescriptor_m __asm__("OBJC_METACLASS_$_MPSMatrixDescriptor");
static const char *const P_MPSMatrixDescriptor[] = {"w-Q:rows", "w-Q:columns", "r-Q:matrices", "w-Q:dataType", "w-Q:rowBytes", "r-Q:matrixBytes", 0};
static const char *const M_MPSMatrixDescriptor[] = {"+matrixDescriptorWithDimensions:columns:rowBytes:dataType:|QQQQ|rows,columns,rowBytes,dataType", "+matrixDescriptorWithRows:columns:rowBytes:dataType:|QQQQ|rows,columns,rowBytes,dataType", 0};
cx_class_t MPSNDArray_c __asm__("OBJC_CLASS_$_MPSNDArray"), MPSNDArray_m __asm__("OBJC_METACLASS_$_MPSNDArray");
static const char *const P_MPSNDArray[] = {"wco:label", "r-Q:dataType", "r-Q:dataTypeSize", "r-Q:numberOfDimensions", "r-o:device", "r-o:parent", 0};
static const char *const M_MPSNDArray[] = {"-initWithDevice:descriptor:|oo|device,descriptor", "-initWithDevice:scalar:|od|device,value", "-initWithBuffer:offset:descriptor:|oQo|buffer,offset,descriptor", 0};
cx_class_t MPSNDArrayDescriptor_c __asm__("OBJC_CLASS_$_MPSNDArrayDescriptor"), MPSNDArrayDescriptor_m __asm__("OBJC_METACLASS_$_MPSNDArrayDescriptor");
static const char *const P_MPSNDArrayDescriptor[] = {"w-Q:dataType", "w-Q:numberOfDimensions", "w-B:preferPackedRows", 0};
static const char *const M_MPSNDArrayDescriptor[] = {"+descriptorWithDataType:shape:|Qo|dataType,shape", "+descriptorWithDataType:dimensionSizes:|QQ|dataType,dimension0", 0};
cx_class_t MPSPredicate_c __asm__("OBJC_CLASS_$_MPSPredicate"), MPSPredicate_m __asm__("OBJC_METACLASS_$_MPSPredicate");
static const char *const P_MPSPredicate[] = {"r-o:predicateBuffer", "r-Q:predicateOffset", 0};
static const char *const M_MPSPredicate[] = {"+predicateWithBuffer:offset:|oQ|buffer,offset", "-initWithBuffer:offset:|oQ|buffer,offset", "-initWithDevice:|o|device", 0};
cx_class_t MPSState_c __asm__("OBJC_CLASS_$_MPSState"), MPSState_m __asm__("OBJC_METACLASS_$_MPSState");
static const char *const P_MPSState[] = {"r-Q:resourceCount", "w-Q:readCount", "r-B:isTemporary", "wco:label", "r-o:resource", 0};
static const char *const M_MPSState[] = {"+temporaryStateWithCommandBuffer:bufferSize:|oQ|cmdBuf,bufferSize", "+temporaryStateWithCommandBuffer:textureDescriptor:|oo|cmdBuf,descriptor", "+temporaryStateWithCommandBuffer:|o|cmdBuf", "-initWithDevice:bufferSize:|oQ|device,bufferSize", "-initWithDevice:textureDescriptor:|oo|device,descriptor", "-initWithResource:|o|resource", "-initWithDevice:resourceList:|oo|device,resourceList", "+temporaryStateWithCommandBuffer:resourceList:|oo|commandBuffer,resourceList", "-initWithResources:|o|resources", 0};
cx_class_t MPSStateResourceList_c __asm__("OBJC_CLASS_$_MPSStateResourceList"), MPSStateResourceList_m __asm__("OBJC_METACLASS_$_MPSStateResourceList");
static const char *const P_MPSStateResourceList[] = {0};
static const char *const M_MPSStateResourceList[] = {"+resourceList||", "+resourceListWithTextureDescriptors:|o|d", "+resourceListWithBufferSizes:|Q|firstSize", 0};
cx_class_t MPSTemporaryMatrix_c __asm__("OBJC_CLASS_$_MPSTemporaryMatrix"), MPSTemporaryMatrix_m __asm__("OBJC_METACLASS_$_MPSTemporaryMatrix");
static const char *const P_MPSTemporaryMatrix[] = {"w-Q:readCount", 0};
static const char *const M_MPSTemporaryMatrix[] = {"+temporaryMatrixWithCommandBuffer:matrixDescriptor:|oo|commandBuffer,matrixDescriptor", "-initWithBuffer:descriptor:|oo|buffer,descriptor", 0};
cx_class_t MPSTemporaryNDArray_c __asm__("OBJC_CLASS_$_MPSTemporaryNDArray"), MPSTemporaryNDArray_m __asm__("OBJC_METACLASS_$_MPSTemporaryNDArray");
static const char *const P_MPSTemporaryNDArray[] = {"w-Q:readCount", 0};
static const char *const M_MPSTemporaryNDArray[] = {"+temporaryNDArrayWithCommandBuffer:descriptor:|oo|commandBuffer,descriptor", "-initWithDevice:descriptor:|oo|device,descriptor", 0};
cx_class_t MPSVector_c __asm__("OBJC_CLASS_$_MPSVector"), MPSVector_m __asm__("OBJC_METACLASS_$_MPSVector");
static const char *const P_MPSVector[] = {"r-o:device", "r-Q:length", "r-Q:vectors", "r-Q:dataType", "r-Q:vectorBytes", "r-Q:offset", "r-o:data", 0};
static const char *const M_MPSVector[] = {"-initWithBuffer:descriptor:|oo|buffer,descriptor", "-initWithBuffer:offset:descriptor:|oQo|buffer,offset,descriptor", "-initWithDevice:descriptor:|oo|device,descriptor", 0};
cx_class_t MPSTemporaryVector_c __asm__("OBJC_CLASS_$_MPSTemporaryVector"), MPSTemporaryVector_m __asm__("OBJC_METACLASS_$_MPSTemporaryVector");
static const char *const P_MPSTemporaryVector[] = {"w-Q:readCount", 0};
static const char *const M_MPSTemporaryVector[] = {"+temporaryVectorWithCommandBuffer:descriptor:|oo|commandBuffer,descriptor", "-initWithBuffer:descriptor:|oo|buffer,descriptor", 0};
cx_class_t MPSVectorDescriptor_c __asm__("OBJC_CLASS_$_MPSVectorDescriptor"), MPSVectorDescriptor_m __asm__("OBJC_METACLASS_$_MPSVectorDescriptor");
static const char *const P_MPSVectorDescriptor[] = {"w-Q:length", "r-Q:vectors", "w-Q:dataType", "r-Q:vectorBytes", 0};
static const char *const M_MPSVectorDescriptor[] = {"+vectorDescriptorWithLength:dataType:|QQ|length,dataType", "+vectorDescriptorWithLength:vectors:vectorBytes:dataType:|QQQQ|length,vectors,vectorBytes,dataType", 0};

/* ---------------------------------------------------------------- MPSMatrix */
cx_class_t MPSMatrixBinaryKernel_c __asm__("OBJC_CLASS_$_MPSMatrixBinaryKernel"), MPSMatrixBinaryKernel_m __asm__("OBJC_METACLASS_$_MPSMatrixBinaryKernel");
static const char *const P_MPSMatrixBinaryKernel[] = {"w-Q:batchStart", "w-Q:batchSize", 0};
static const char *const M_MPSMatrixBinaryKernel[] = {0};
cx_class_t MPSMatrixCopy_c __asm__("OBJC_CLASS_$_MPSMatrixCopy"), MPSMatrixCopy_m __asm__("OBJC_METACLASS_$_MPSMatrixCopy");
static const char *const P_MPSMatrixCopy[] = {"r-Q:copyRows", "r-Q:copyColumns", "r-B:sourcesAreTransposed", "r-B:destinationsAreTransposed", 0};
static const char *const M_MPSMatrixCopy[] = {"-initWithDevice:|o|device", "-initWithCoder:device:|oo|aDecoder,device", 0};
cx_class_t MPSMatrixCopyDescriptor_c __asm__("OBJC_CLASS_$_MPSMatrixCopyDescriptor"), MPSMatrixCopyDescriptor_m __asm__("OBJC_METACLASS_$_MPSMatrixCopyDescriptor");
static const char *const P_MPSMatrixCopyDescriptor[] = {0};
static const char *const M_MPSMatrixCopyDescriptor[] = {"-initWithDevice:count:|oQ|device,count", "-initWithSourceMatrices:destinationMatrices:offsetVector:offset:|oooQ|sourceMatrices,destinationMatrices,offsets,byteOffset", 0};
cx_class_t MPSMatrixUnaryKernel_c __asm__("OBJC_CLASS_$_MPSMatrixUnaryKernel"), MPSMatrixUnaryKernel_m __asm__("OBJC_METACLASS_$_MPSMatrixUnaryKernel");
static const char *const P_MPSMatrixUnaryKernel[] = {"w-Q:batchStart", "w-Q:batchSize", 0};
static const char *const M_MPSMatrixUnaryKernel[] = {0};
cx_class_t MPSMatrixDecompositionCholesky_c __asm__("OBJC_CLASS_$_MPSMatrixDecompositionCholesky"), MPSMatrixDecompositionCholesky_m __asm__("OBJC_METACLASS_$_MPSMatrixDecompositionCholesky");
static const char *const P_MPSMatrixDecompositionCholesky[] = {0};
static const char *const M_MPSMatrixDecompositionCholesky[] = {"-initWithDevice:lower:order:|oBQ|device,lower,order", 0};
cx_class_t MPSMatrixDecompositionLU_c __asm__("OBJC_CLASS_$_MPSMatrixDecompositionLU"), MPSMatrixDecompositionLU_m __asm__("OBJC_METACLASS_$_MPSMatrixDecompositionLU");
static const char *const P_MPSMatrixDecompositionLU[] = {0};
static const char *const M_MPSMatrixDecompositionLU[] = {"-initWithDevice:rows:columns:|oQQ|device,rows,columns", 0};
cx_class_t MPSMatrixFindTopK_c __asm__("OBJC_CLASS_$_MPSMatrixFindTopK"), MPSMatrixFindTopK_m __asm__("OBJC_METACLASS_$_MPSMatrixFindTopK");
static const char *const P_MPSMatrixFindTopK[] = {"w-Q:sourceRows", "w-Q:sourceColumns", "w-Q:indexOffset", "w-Q:numberOfTopKValues", 0};
static const char *const M_MPSMatrixFindTopK[] = {"-initWithDevice:numberOfTopKValues:|oQ|device,numberOfTopKValues", "-initWithDevice:|o|device", "-initWithCoder:device:|oo|aDecoder,device", 0};
cx_class_t MPSMatrixSoftMax_c __asm__("OBJC_CLASS_$_MPSMatrixSoftMax"), MPSMatrixSoftMax_m __asm__("OBJC_METACLASS_$_MPSMatrixSoftMax");
static const char *const P_MPSMatrixSoftMax[] = {"w-Q:sourceRows", "w-Q:sourceColumns", 0};
static const char *const M_MPSMatrixSoftMax[] = {"-initWithDevice:|o|device", "-initWithCoder:device:|oo|aDecoder,device", 0};
cx_class_t MPSMatrixLogSoftMax_c __asm__("OBJC_CLASS_$_MPSMatrixLogSoftMax"), MPSMatrixLogSoftMax_m __asm__("OBJC_METACLASS_$_MPSMatrixLogSoftMax");
static const char *const P_MPSMatrixLogSoftMax[] = {0};
static const char *const M_MPSMatrixLogSoftMax[] = {0};
cx_class_t MPSMatrixSoftMaxGradient_c __asm__("OBJC_CLASS_$_MPSMatrixSoftMaxGradient"), MPSMatrixSoftMaxGradient_m __asm__("OBJC_METACLASS_$_MPSMatrixSoftMaxGradient");
static const char *const P_MPSMatrixSoftMaxGradient[] = {"w-Q:sourceRows", "w-Q:sourceColumns", 0};
static const char *const M_MPSMatrixSoftMaxGradient[] = {"-initWithDevice:|o|device", "-initWithCoder:device:|oo|aDecoder,device", 0};
cx_class_t MPSMatrixLogSoftMaxGradient_c __asm__("OBJC_CLASS_$_MPSMatrixLogSoftMaxGradient"), MPSMatrixLogSoftMaxGradient_m __asm__("OBJC_METACLASS_$_MPSMatrixLogSoftMaxGradient");
static const char *const P_MPSMatrixLogSoftMaxGradient[] = {0};
static const char *const M_MPSMatrixLogSoftMaxGradient[] = {0};
cx_class_t MPSMatrixMultiplication_c __asm__("OBJC_CLASS_$_MPSMatrixMultiplication"), MPSMatrixMultiplication_m __asm__("OBJC_METACLASS_$_MPSMatrixMultiplication");
static const char *const P_MPSMatrixMultiplication[] = {"w-Q:batchStart", "w-Q:batchSize", 0};
static const char *const M_MPSMatrixMultiplication[] = {"-initWithDevice:resultRows:resultColumns:interiorColumns:|oQQQ|device,resultRows,resultColumns,interiorColumns", "-initWithDevice:|o|device", 0};
cx_class_t MPSMatrixRandom_c __asm__("OBJC_CLASS_$_MPSMatrixRandom"), MPSMatrixRandom_m __asm__("OBJC_METACLASS_$_MPSMatrixRandom");
static const char *const P_MPSMatrixRandom[] = {"r-Q:destinationDataType", "r-Q:distributionType", "w-Q:batchStart", "w-Q:batchSize", 0};
static const char *const M_MPSMatrixRandom[] = {"-initWithDevice:|o|device", 0};
cx_class_t MPSMatrixRandomDistributionDescriptor_c __asm__("OBJC_CLASS_$_MPSMatrixRandomDistributionDescriptor"), MPSMatrixRandomDistributionDescriptor_m __asm__("OBJC_METACLASS_$_MPSMatrixRandomDistributionDescriptor");
static const char *const P_MPSMatrixRandomDistributionDescriptor[] = {"w-Q:distributionType", "w-f:minimum", "w-f:maximum", "w-f:mean", "w-f:standardDeviation", 0};
static const char *const M_MPSMatrixRandomDistributionDescriptor[] = {"+uniformDistributionDescriptorWithMinimum:maximum:|ff|minimum,maximum", "+normalDistributionDescriptorWithMean:standardDeviation:|ff|mean,standardDeviation", "+normalDistributionDescriptorWithMean:standardDeviation:minimum:maximum:|ffff|mean,standardDeviation,minimum,maximum", "*defaultDistributionDescriptor||", 0};
cx_class_t MPSMatrixRandomMTGP32_c __asm__("OBJC_CLASS_$_MPSMatrixRandomMTGP32"), MPSMatrixRandomMTGP32_m __asm__("OBJC_METACLASS_$_MPSMatrixRandomMTGP32");
static const char *const P_MPSMatrixRandomMTGP32[] = {0};
static const char *const M_MPSMatrixRandomMTGP32[] = {"-initWithDevice:|o|device", "-initWithDevice:destinationDataType:seed:distributionDescriptor:|oQQo|device,destinationDataType,seed,distributionDescriptor", "-initWithDevice:destinationDataType:seed:|oQQ|device,destinationDataType,seed", "-initWithCoder:device:|oo|aDecoder,device", 0};
cx_class_t MPSMatrixRandomPhilox_c __asm__("OBJC_CLASS_$_MPSMatrixRandomPhilox"), MPSMatrixRandomPhilox_m __asm__("OBJC_METACLASS_$_MPSMatrixRandomPhilox");
static const char *const P_MPSMatrixRandomPhilox[] = {0};
static const char *const M_MPSMatrixRandomPhilox[] = {"-initWithDevice:|o|device", "-initWithDevice:destinationDataType:seed:distributionDescriptor:|oQQo|device,destinationDataType,seed,distributionDescriptor", "-initWithDevice:destinationDataType:seed:|oQQ|device,destinationDataType,seed", "-initWithCoder:device:|oo|aDecoder,device", 0};
cx_class_t MPSMatrixSolveCholesky_c __asm__("OBJC_CLASS_$_MPSMatrixSolveCholesky"), MPSMatrixSolveCholesky_m __asm__("OBJC_METACLASS_$_MPSMatrixSolveCholesky");
static const char *const P_MPSMatrixSolveCholesky[] = {0};
static const char *const M_MPSMatrixSolveCholesky[] = {"-initWithDevice:upper:order:numberOfRightHandSides:|oBQQ|device,upper,order,numberOfRightHandSides", 0};
cx_class_t MPSMatrixSolveLU_c __asm__("OBJC_CLASS_$_MPSMatrixSolveLU"), MPSMatrixSolveLU_m __asm__("OBJC_METACLASS_$_MPSMatrixSolveLU");
static const char *const P_MPSMatrixSolveLU[] = {0};
static const char *const M_MPSMatrixSolveLU[] = {"-initWithDevice:transpose:order:numberOfRightHandSides:|oBQQ|device,transpose,order,numberOfRightHandSides", 0};
cx_class_t MPSMatrixSolveTriangular_c __asm__("OBJC_CLASS_$_MPSMatrixSolveTriangular"), MPSMatrixSolveTriangular_m __asm__("OBJC_METACLASS_$_MPSMatrixSolveTriangular");
static const char *const P_MPSMatrixSolveTriangular[] = {0};
static const char *const M_MPSMatrixSolveTriangular[] = {0};
cx_class_t MPSMatrixVectorMultiplication_c __asm__("OBJC_CLASS_$_MPSMatrixVectorMultiplication"), MPSMatrixVectorMultiplication_m __asm__("OBJC_METACLASS_$_MPSMatrixVectorMultiplication");
static const char *const P_MPSMatrixVectorMultiplication[] = {0};
static const char *const M_MPSMatrixVectorMultiplication[] = {"-initWithDevice:transpose:rows:columns:alpha:beta:|oBQQdd|device,transpose,rows,columns,alpha,beta", "-initWithDevice:rows:columns:|oQQ|device,rows,columns", "-initWithDevice:|o|device", 0};

/* ---------------------------------------------------------------- MailKit */
cx_class_t MEAddressAnnotation_c __asm__("OBJC_CLASS_$_MEAddressAnnotation"), MEAddressAnnotation_m __asm__("OBJC_METACLASS_$_MEAddressAnnotation");
static const char *const P_MEAddressAnnotation[] = {0};
static const char *const M_MEAddressAnnotation[] = {"+errorWithLocalizedDescription:|o|localizedDescription", "+warningWithLocalizedDescription:|o|localizedDescription", "+successWithLocalizedDescription:|o|localizedDescription", 0};
cx_class_t MEComposeContext_c __asm__("OBJC_CLASS_$_MEComposeContext"), MEComposeContext_m __asm__("OBJC_METACLASS_$_MEComposeContext");
static const char *const P_MEComposeContext[] = {"r-o:contextID", "r-o:originalMessage", "r-q:action", "r-B:isEncrypted", "r-B:shouldEncrypt", "r-B:isSigned", "r-B:shouldSign", 0};
static const char *const M_MEComposeContext[] = {0};
cx_class_t MEComposeSession_c __asm__("OBJC_CLASS_$_MEComposeSession"), MEComposeSession_m __asm__("OBJC_METACLASS_$_MEComposeSession");
static const char *const P_MEComposeSession[] = {"r-o:sessionID", "r-o:mailMessage", "r-o:composeContext", 0};
static const char *const M_MEComposeSession[] = {0};
cx_class_t MEDecodedMessage_c __asm__("OBJC_CLASS_$_MEDecodedMessage"), MEDecodedMessage_m __asm__("OBJC_METACLASS_$_MEDecodedMessage");
static const char *const P_MEDecodedMessage[] = {"rco:rawData", "r-o:securityInformation", "r-o:context", "r-o:banner", 0};
static const char *const M_MEDecodedMessage[] = {"-initWithData:securityInformation:context:|ooo|rawData,securityInformation,context", "-initWithData:securityInformation:context:banner:|oooo|rawData,securityInformation,context,banner", 0};
cx_class_t MEDecodedMessageBanner_c __asm__("OBJC_CLASS_$_MEDecodedMessageBanner"), MEDecodedMessageBanner_m __asm__("OBJC_METACLASS_$_MEDecodedMessageBanner");
static const char *const P_MEDecodedMessageBanner[] = {"r-o:title", "r-o:primaryActionTitle", "r-B:dismissable:isDismissable", 0};
static const char *const M_MEDecodedMessageBanner[] = {"-initWithTitle:primaryActionTitle:dismissable:|ooB|title,primaryActionTitle,dismissable", 0};
cx_class_t MEEmailAddress_c __asm__("OBJC_CLASS_$_MEEmailAddress"), MEEmailAddress_m __asm__("OBJC_METACLASS_$_MEEmailAddress");
static const char *const P_MEEmailAddress[] = {"rco:rawString", "rco:addressString", 0};
static const char *const M_MEEmailAddress[] = {"-initWithRawString:|o|rawString", 0};
cx_class_t MEEncodedOutgoingMessage_c __asm__("OBJC_CLASS_$_MEEncodedOutgoingMessage"), MEEncodedOutgoingMessage_m __asm__("OBJC_METACLASS_$_MEEncodedOutgoingMessage");
static const char *const P_MEEncodedOutgoingMessage[] = {"rco:rawData", "r-B:isSigned", "r-B:isEncrypted", 0};
static const char *const M_MEEncodedOutgoingMessage[] = {"-initWithRawData:isSigned:isEncrypted:|oBB|rawData,isSigned,isEncrypted", 0};
cx_class_t MEExtensionManager_c __asm__("OBJC_CLASS_$_MEExtensionManager"), MEExtensionManager_m __asm__("OBJC_METACLASS_$_MEExtensionManager");
static const char *const P_MEExtensionManager[] = {0};
static const char *const M_MEExtensionManager[] = {0};
cx_class_t MEExtensionViewController_c __asm__("OBJC_CLASS_$_MEExtensionViewController"), MEExtensionViewController_m __asm__("OBJC_METACLASS_$_MEExtensionViewController");
static const char *const P_MEExtensionViewController[] = {0};
static const char *const M_MEExtensionViewController[] = {0};
cx_class_t MEMessage_c __asm__("OBJC_CLASS_$_MEMessage"), MEMessage_m __asm__("OBJC_METACLASS_$_MEMessage");
static const char *const P_MEMessage[] = {"r-q:state", "r-q:encryptionState", "rco:subject", "rco:fromAddress", "rco:toAddresses", "rco:ccAddresses", "rco:bccAddresses", "rco:replyToAddresses", "rco:allRecipientAddresses", "rco:dateSent", "rco:dateReceived", "rco:headers", "rco:rawData", 0};
static const char *const M_MEMessage[] = {0};
cx_class_t MEMessageAction_c __asm__("OBJC_CLASS_$_MEMessageAction"), MEMessageAction_m __asm__("OBJC_METACLASS_$_MEMessageAction");
static const char *const P_MEMessageAction[] = {0};
static const char *const M_MEMessageAction[] = {"+flagActionWithFlag:|q|flag", "+setBackgroundColorActionWithColor:|q|color", 0};
cx_class_t MEMessageActionDecision_c __asm__("OBJC_CLASS_$_MEMessageActionDecision"), MEMessageActionDecision_m __asm__("OBJC_METACLASS_$_MEMessageActionDecision");
static const char *const P_MEMessageActionDecision[] = {0};
static const char *const M_MEMessageActionDecision[] = {"+decisionApplyingAction:|o|action", "+decisionApplyingActions:|o|actions", 0};
cx_class_t MEMessageEncodingResult_c __asm__("OBJC_CLASS_$_MEMessageEncodingResult"), MEMessageEncodingResult_m __asm__("OBJC_METACLASS_$_MEMessageEncodingResult");
static const char *const P_MEMessageEncodingResult[] = {"rco:encodedMessage", "rco:signingError", "rco:encryptionError", 0};
static const char *const M_MEMessageEncodingResult[] = {"-initWithEncodedMessage:signingError:encryptionError:|ooo|encodedMessage,signingError,encryptionError", 0};
cx_class_t MEMessageSecurityInformation_c __asm__("OBJC_CLASS_$_MEMessageSecurityInformation"), MEMessageSecurityInformation_m __asm__("OBJC_METACLASS_$_MEMessageSecurityInformation");
static const char *const P_MEMessageSecurityInformation[] = {"r-o:signers", "r-B:isEncrypted", "r-o:signingError", "r-o:encryptionError", "r-B:shouldBlockRemoteContent", "r-o:localizedRemoteContentBlockingReason", 0};
static const char *const M_MEMessageSecurityInformation[] = {"-initWithSigners:isEncrypted:signingError:encryptionError:|oBoo|signers,isEncrypted,signingError,encryptionError", 0};
cx_class_t MEMessageSigner_c __asm__("OBJC_CLASS_$_MEMessageSigner"), MEMessageSigner_m __asm__("OBJC_METACLASS_$_MEMessageSigner");
static const char *const P_MEMessageSigner[] = {"rco:emailAddresses", "rco:label", "r-o:context", 0};
static const char *const M_MEMessageSigner[] = {"-initWithEmailAddresses:signatureLabel:context:|ooo|emailAddresses,label,context", 0};
cx_class_t MEOutgoingMessageEncodingStatus_c __asm__("OBJC_CLASS_$_MEOutgoingMessageEncodingStatus"), MEOutgoingMessageEncodingStatus_m __asm__("OBJC_METACLASS_$_MEOutgoingMessageEncodingStatus");
static const char *const P_MEOutgoingMessageEncodingStatus[] = {"r-B:canSign", "r-B:canEncrypt", "rco:securityError", "rco:addressesFailingEncryption", 0};
static const char *const M_MEOutgoingMessageEncodingStatus[] = {"-initWithCanSign:canEncrypt:securityError:addressesFailingEncryption:|BBoo|canSign,canEncrypt,securityError,addressesFailingEncryption", 0};

/* ---------------------------------------------------------------- MapKit */
cx_class_t MKAddress_c __asm__("OBJC_CLASS_$_MKAddress"), MKAddress_m __asm__("OBJC_METACLASS_$_MKAddress");
static const char *const P_MKAddress[] = {"rco:fullAddress", "rco:shortAddress", 0};
static const char *const M_MKAddress[] = {"-initWithFullAddress:shortAddress:|oo|fullAddress,shortAddress", 0};
cx_class_t MKAddressFilter_c __asm__("OBJC_CLASS_$_MKAddressFilter"), MKAddressFilter_m __asm__("OBJC_METACLASS_$_MKAddressFilter");
static const char *const P_MKAddressFilter[] = {0};
static const char *const M_MKAddressFilter[] = {"-initIncludingOptions:|Q|options", "-initExcludingOptions:|Q|options", 0};
cx_class_t MKAddressRepresentations_c __asm__("OBJC_CLASS_$_MKAddressRepresentations"), MKAddressRepresentations_m __asm__("OBJC_METACLASS_$_MKAddressRepresentations");
static const char *const P_MKAddressRepresentations[] = {"rco:cityName", "rco:cityWithContext", "rco:regionName", "rco:regionCode", 0};
static const char *const M_MKAddressRepresentations[] = {0};
cx_class_t MKClusterAnnotation_c __asm__("OBJC_CLASS_$_MKClusterAnnotation"), MKClusterAnnotation_m __asm__("OBJC_METACLASS_$_MKClusterAnnotation");
static const char *const P_MKClusterAnnotation[] = {"wco:title", "wco:subtitle", "r-o:memberAnnotations", 0};
static const char *const M_MKClusterAnnotation[] = {"-initWithMemberAnnotations:|o|memberAnnotations", 0};
cx_class_t MKDirectionsResponse_c __asm__("OBJC_CLASS_$_MKDirectionsResponse"), MKDirectionsResponse_m __asm__("OBJC_METACLASS_$_MKDirectionsResponse");
static const char *const P_MKDirectionsResponse[] = {"r-o:source", "r-o:destination", "r-o:routes", 0};
static const char *const M_MKDirectionsResponse[] = {0};
cx_class_t MKETAResponse_c __asm__("OBJC_CLASS_$_MKETAResponse"), MKETAResponse_m __asm__("OBJC_METACLASS_$_MKETAResponse");
static const char *const P_MKETAResponse[] = {"r-o:source", "r-o:destination", "r-d:expectedTravelTime", "r-d:distance", "r-o:expectedArrivalDate", "r-o:expectedDepartureDate", "r-Q:transportType", 0};
static const char *const M_MKETAResponse[] = {0};
cx_class_t MKGeoJSONDecoder_c __asm__("OBJC_CLASS_$_MKGeoJSONDecoder"), MKGeoJSONDecoder_m __asm__("OBJC_METACLASS_$_MKGeoJSONDecoder");
static const char *const P_MKGeoJSONDecoder[] = {0};
static const char *const M_MKGeoJSONDecoder[] = {0};
cx_class_t MKGeoJSONFeature_c __asm__("OBJC_CLASS_$_MKGeoJSONFeature"), MKGeoJSONFeature_m __asm__("OBJC_METACLASS_$_MKGeoJSONFeature");
static const char *const P_MKGeoJSONFeature[] = {"r-o:identifier", "r-o:properties", "r-o:geometry", 0};
static const char *const M_MKGeoJSONFeature[] = {0};
cx_class_t MKGeocodingRequest_c __asm__("OBJC_CLASS_$_MKGeocodingRequest"), MKGeocodingRequest_m __asm__("OBJC_METACLASS_$_MKGeocodingRequest");
static const char *const P_MKGeocodingRequest[] = {"r-B:cancelled:isCancelled", "r-B:loading:isLoading", "rco:addressString", "w-4:region", "w-o:preferredLocale", 0};
static const char *const M_MKGeocodingRequest[] = {"-initWithAddressString:|o|addressString", 0};
cx_class_t MKGradientPolylineRenderer_c __asm__("OBJC_CLASS_$_MKGradientPolylineRenderer"), MKGradientPolylineRenderer_m __asm__("OBJC_METACLASS_$_MKGradientPolylineRenderer");
static const char *const P_MKGradientPolylineRenderer[] = {"rco:locations", "rco:colors", 0};
static const char *const M_MKGradientPolylineRenderer[] = {0};
cx_class_t MKHybridMapConfiguration_c __asm__("OBJC_CLASS_$_MKHybridMapConfiguration"), MKHybridMapConfiguration_m __asm__("OBJC_METACLASS_$_MKHybridMapConfiguration");
static const char *const P_MKHybridMapConfiguration[] = {"wco:pointOfInterestFilter", "w-B:showsTraffic", 0};
static const char *const M_MKHybridMapConfiguration[] = {"-initWithElevationStyle:|q|elevationStyle", 0};
cx_class_t MKImageryMapConfiguration_c __asm__("OBJC_CLASS_$_MKImageryMapConfiguration"), MKImageryMapConfiguration_m __asm__("OBJC_METACLASS_$_MKImageryMapConfiguration");
static const char *const P_MKImageryMapConfiguration[] = {0};
static const char *const M_MKImageryMapConfiguration[] = {"-initWithElevationStyle:|q|elevationStyle", 0};
cx_class_t MKLocalSearchCompletion_c __asm__("OBJC_CLASS_$_MKLocalSearchCompletion"), MKLocalSearchCompletion_m __asm__("OBJC_METACLASS_$_MKLocalSearchCompletion");
static const char *const P_MKLocalSearchCompletion[] = {"r-o:title", "r-o:titleHighlightRanges", "r-o:subtitle", "r-o:subtitleHighlightRanges", 0};
static const char *const M_MKLocalSearchCompletion[] = {0};
cx_class_t MKLocalSearchResponse_c __asm__("OBJC_CLASS_$_MKLocalSearchResponse"), MKLocalSearchResponse_m __asm__("OBJC_METACLASS_$_MKLocalSearchResponse");
static const char *const P_MKLocalSearchResponse[] = {"r-o:mapItems", "r-4:boundingRegion", 0};
static const char *const M_MKLocalSearchResponse[] = {0};
cx_class_t MKLookAroundScene_c __asm__("OBJC_CLASS_$_MKLookAroundScene"), MKLookAroundScene_m __asm__("OBJC_METACLASS_$_MKLookAroundScene");
static const char *const P_MKLookAroundScene[] = {0};
static const char *const M_MKLookAroundScene[] = {0};
cx_class_t MKLookAroundSceneRequest_c __asm__("OBJC_CLASS_$_MKLookAroundSceneRequest"), MKLookAroundSceneRequest_m __asm__("OBJC_METACLASS_$_MKLookAroundSceneRequest");
static const char *const P_MKLookAroundSceneRequest[] = {"r-P:coordinate", "r-o:mapItem", "r-B:cancelled:isCancelled", "r-B:loading:isLoading", 0};
static const char *const M_MKLookAroundSceneRequest[] = {"-initWithCoordinate:|P|coordinate", "-initWithMapItem:|o|mapItem", 0};
cx_class_t MKLookAroundSnapshot_c __asm__("OBJC_CLASS_$_MKLookAroundSnapshot"), MKLookAroundSnapshot_m __asm__("OBJC_METACLASS_$_MKLookAroundSnapshot");
static const char *const P_MKLookAroundSnapshot[] = {"r-o:image", 0};
static const char *const M_MKLookAroundSnapshot[] = {0};
cx_class_t MKLookAroundSnapshotOptions_c __asm__("OBJC_CLASS_$_MKLookAroundSnapshotOptions"), MKLookAroundSnapshotOptions_m __asm__("OBJC_METACLASS_$_MKLookAroundSnapshotOptions");
static const char *const P_MKLookAroundSnapshotOptions[] = {"wco:pointOfInterestFilter", "w-P:size", "wco:traitCollection", 0};
static const char *const M_MKLookAroundSnapshotOptions[] = {0};
cx_class_t MKLookAroundSnapshotter_c __asm__("OBJC_CLASS_$_MKLookAroundSnapshotter"), MKLookAroundSnapshotter_m __asm__("OBJC_METACLASS_$_MKLookAroundSnapshotter");
static const char *const P_MKLookAroundSnapshotter[] = {"r-B:loading:isLoading", 0};
static const char *const M_MKLookAroundSnapshotter[] = {"-initWithScene:options:|oo|scene,options", 0};
cx_class_t MKLookAroundViewController_c __asm__("OBJC_CLASS_$_MKLookAroundViewController"), MKLookAroundViewController_m __asm__("OBJC_METACLASS_$_MKLookAroundViewController");
static const char *const P_MKLookAroundViewController[] = {"w-o:delegate", "wco:scene", "w-B:navigationEnabled:isNavigationEnabled", "w-B:showsRoadLabels", "wco:pointOfInterestFilter", "w-q:badgePosition", 0};
static const char *const M_MKLookAroundViewController[] = {"-initWithScene:|o|scene", "-initWithNibName:bundle:|oo|nibNameOrNil,nibBundleOrNil", 0};
cx_class_t MKMapCameraBoundary_c __asm__("OBJC_CLASS_$_MKMapCameraBoundary"), MKMapCameraBoundary_m __asm__("OBJC_METACLASS_$_MKMapCameraBoundary");
static const char *const P_MKMapCameraBoundary[] = {"r-4:mapRect", "r-4:region", 0};
static const char *const M_MKMapCameraBoundary[] = {0};
cx_class_t MKMapItemAnnotation_c __asm__("OBJC_CLASS_$_MKMapItemAnnotation"), MKMapItemAnnotation_m __asm__("OBJC_METACLASS_$_MKMapItemAnnotation");
static const char *const P_MKMapItemAnnotation[] = {"r-o:mapItem", 0};
static const char *const M_MKMapItemAnnotation[] = {"-initWithMapItem:|o|mapItem", 0};
cx_class_t MKMapItemDetailSelectionAccessoryPresentationStyle_c __asm__("OBJC_CLASS_$_MKMapItemDetailSelectionAccessoryPresentationStyle"), MKMapItemDetailSelectionAccessoryPresentationStyle_m __asm__("OBJC_METACLASS_$_MKMapItemDetailSelectionAccessoryPresentationStyle");
static const char *const P_MKMapItemDetailSelectionAccessoryPresentationStyle[] = {0};
static const char *const M_MKMapItemDetailSelectionAccessoryPresentationStyle[] = {"+automaticWithPresentationViewController:|o|presentationViewController", "+calloutWithCalloutStyle:|q|style", "+sheetPresentedFromViewController:sheetPresentedFromViewController:|oo|viewController,viewController", 0};
cx_class_t MKMapItemDetailViewController_c __asm__("OBJC_CLASS_$_MKMapItemDetailViewController"), MKMapItemDetailViewController_m __asm__("OBJC_METACLASS_$_MKMapItemDetailViewController");
static const char *const P_MKMapItemDetailViewController[] = {"w-o:mapItem", "w-o:delegate", 0};
static const char *const M_MKMapItemDetailViewController[] = {"-initWithMapItem:displaysMap:|oB|mapItem,displaysMap", "-initWithMapItem:|o|mapItem", 0};
cx_class_t MKMapItemIdentifier_c __asm__("OBJC_CLASS_$_MKMapItemIdentifier"), MKMapItemIdentifier_m __asm__("OBJC_METACLASS_$_MKMapItemIdentifier");
static const char *const P_MKMapItemIdentifier[] = {"r-o:identifierString", 0};
static const char *const M_MKMapItemIdentifier[] = {"-initWithIdentifierString:|o|string", 0};
cx_class_t MKMapItemRequest_c __asm__("OBJC_CLASS_$_MKMapItemRequest"), MKMapItemRequest_m __asm__("OBJC_METACLASS_$_MKMapItemRequest");
static const char *const P_MKMapItemRequest[] = {"r-o:mapItemIdentifier", "r-o:mapFeatureAnnotation", "r-o:featureAnnotation", "r-B:cancelled:isCancelled", "r-B:loading:isLoading", 0};
static const char *const M_MKMapItemRequest[] = {"-initWithMapItemIdentifier:|o|identifier", "-initWithMapFeatureAnnotation:|o|mapFeatureAnnotation", 0};
cx_class_t MKMapSnapshot_c __asm__("OBJC_CLASS_$_MKMapSnapshot"), MKMapSnapshot_m __asm__("OBJC_METACLASS_$_MKMapSnapshot");
static const char *const P_MKMapSnapshot[] = {"r-o:image", "r-o:traitCollection", "r-o:appearance", 0};
static const char *const M_MKMapSnapshot[] = {0};
cx_class_t MKMultiPolygon_c __asm__("OBJC_CLASS_$_MKMultiPolygon"), MKMultiPolygon_m __asm__("OBJC_METACLASS_$_MKMultiPolygon");
static const char *const P_MKMultiPolygon[] = {"rco:polygons", 0};
static const char *const M_MKMultiPolygon[] = {"-initWithPolygons:|o|polygons", 0};
cx_class_t MKMultiPolygonRenderer_c __asm__("OBJC_CLASS_$_MKMultiPolygonRenderer"), MKMultiPolygonRenderer_m __asm__("OBJC_METACLASS_$_MKMultiPolygonRenderer");
static const char *const P_MKMultiPolygonRenderer[] = {"r-o:multiPolygon", 0};
static const char *const M_MKMultiPolygonRenderer[] = {"-initWithMultiPolygon:|o|multiPolygon", 0};
cx_class_t MKMultiPolyline_c __asm__("OBJC_CLASS_$_MKMultiPolyline"), MKMultiPolyline_m __asm__("OBJC_METACLASS_$_MKMultiPolyline");
static const char *const P_MKMultiPolyline[] = {"rco:polylines", 0};
static const char *const M_MKMultiPolyline[] = {"-initWithPolylines:|o|polylines", 0};
cx_class_t MKMultiPolylineRenderer_c __asm__("OBJC_CLASS_$_MKMultiPolylineRenderer"), MKMultiPolylineRenderer_m __asm__("OBJC_METACLASS_$_MKMultiPolylineRenderer");
static const char *const P_MKMultiPolylineRenderer[] = {"r-o:multiPolyline", 0};
static const char *const M_MKMultiPolylineRenderer[] = {"-initWithMultiPolyline:|o|multiPolyline", 0};
cx_class_t MKPitchControl_c __asm__("OBJC_CLASS_$_MKPitchControl"), MKPitchControl_m __asm__("OBJC_METACLASS_$_MKPitchControl");
static const char *const P_MKPitchControl[] = {"w-o:mapView", 0};
static const char *const M_MKPitchControl[] = {"+pitchControlWithMapView:|o|mapView", 0};
cx_class_t MKReverseGeocodingRequest_c __asm__("OBJC_CLASS_$_MKReverseGeocodingRequest"), MKReverseGeocodingRequest_m __asm__("OBJC_METACLASS_$_MKReverseGeocodingRequest");
static const char *const P_MKReverseGeocodingRequest[] = {"r-B:cancelled:isCancelled", "r-B:loading:isLoading", "rco:location", "w-o:preferredLocale", 0};
static const char *const M_MKReverseGeocodingRequest[] = {"-initWithLocation:|o|location", 0};
cx_class_t MKRoute_c __asm__("OBJC_CLASS_$_MKRoute"), MKRoute_m __asm__("OBJC_METACLASS_$_MKRoute");
static const char *const P_MKRoute[] = {"r-o:name", "r-o:advisoryNotices", "r-d:distance", "r-d:expectedTravelTime", "r-Q:transportType", "r-o:polyline", "r-o:steps", "r-B:hasTolls", "r-B:hasHighways", 0};
static const char *const M_MKRoute[] = {0};
cx_class_t MKRouteStep_c __asm__("OBJC_CLASS_$_MKRouteStep"), MKRouteStep_m __asm__("OBJC_METACLASS_$_MKRouteStep");
static const char *const P_MKRouteStep[] = {"r-o:instructions", "r-o:notice", "r-o:polyline", "r-d:distance", "r-Q:transportType", 0};
static const char *const M_MKRouteStep[] = {0};
cx_class_t MKSelectionAccessory_c __asm__("OBJC_CLASS_$_MKSelectionAccessory"), MKSelectionAccessory_m __asm__("OBJC_METACLASS_$_MKSelectionAccessory");
static const char *const P_MKSelectionAccessory[] = {0};
static const char *const M_MKSelectionAccessory[] = {"+mapItemDetailWithPresentationStyle:|o|presentationStyle", 0};
cx_class_t MKTileOverlay_c __asm__("OBJC_CLASS_$_MKTileOverlay"), MKTileOverlay_m __asm__("OBJC_METACLASS_$_MKTileOverlay");
static const char *const P_MKTileOverlay[] = {"w-P:tileSize", "w-B:geometryFlipped:isGeometryFlipped", "w-q:minimumZ", "w-q:maximumZ", "r-o:URLTemplate", "w-B:canReplaceMapContent", 0};
static const char *const M_MKTileOverlay[] = {"-initWithURLTemplate:|o|URLTemplate", 0};
cx_class_t MKTileOverlayRenderer_c __asm__("OBJC_CLASS_$_MKTileOverlayRenderer"), MKTileOverlayRenderer_m __asm__("OBJC_METACLASS_$_MKTileOverlayRenderer");
static const char *const P_MKTileOverlayRenderer[] = {0};
static const char *const M_MKTileOverlayRenderer[] = {"-initWithTileOverlay:|o|overlay", 0};
cx_class_t MKUserLocationView_c __asm__("OBJC_CLASS_$_MKUserLocationView"), MKUserLocationView_m __asm__("OBJC_METACLASS_$_MKUserLocationView");
static const char *const P_MKUserLocationView[] = {0};
static const char *const M_MKUserLocationView[] = {0};
cx_class_t MKZoomControl_c __asm__("OBJC_CLASS_$_MKZoomControl"), MKZoomControl_m __asm__("OBJC_METACLASS_$_MKZoomControl");
static const char *const P_MKZoomControl[] = {"w-o:mapView", 0};
static const char *const M_MKZoomControl[] = {"+zoomControlWithMapView:|o|mapView", 0};

/* ---------------------------------------------------------------- MetalFX */
cx_class_t MTLFXFrameInterpolatorDescriptor_c __asm__("OBJC_CLASS_$_MTLFXFrameInterpolatorDescriptor"), MTLFXFrameInterpolatorDescriptor_m __asm__("OBJC_METACLASS_$_MTLFXFrameInterpolatorDescriptor");
static const char *const P_MTLFXFrameInterpolatorDescriptor[] = {"w-Q:colorTextureFormat", "w-Q:outputTextureFormat", "w-Q:depthTextureFormat", "w-Q:motionTextureFormat", "w-Q:uiTextureFormat", "w-o:scaler", "w-Q:inputWidth", "w-Q:inputHeight", "w-Q:outputWidth", "w-Q:outputHeight", "w-B:distortionTextureEnabled:isDistortionTextureEnabled", "w-B:requiresPrevColorTexture", 0};
static const char *const M_MTLFXFrameInterpolatorDescriptor[] = {0};
cx_class_t MTLFXTemporalDenoisedScalerDescriptor_c __asm__("OBJC_CLASS_$_MTLFXTemporalDenoisedScalerDescriptor"), MTLFXTemporalDenoisedScalerDescriptor_m __asm__("OBJC_METACLASS_$_MTLFXTemporalDenoisedScalerDescriptor");
static const char *const P_MTLFXTemporalDenoisedScalerDescriptor[] = {"w-Q:colorTextureFormat", "w-Q:depthTextureFormat", "w-Q:motionTextureFormat", "w-Q:diffuseAlbedoTextureFormat", "w-Q:specularAlbedoTextureFormat", "w-Q:normalTextureFormat", "w-Q:roughnessTextureFormat", "w-Q:specularHitDistanceTextureFormat", "w-Q:denoiseStrengthMaskTextureFormat", "w-Q:transparencyOverlayTextureFormat", "w-Q:outputTextureFormat", "w-Q:inputWidth", "w-Q:inputHeight", "w-Q:outputWidth", "w-Q:outputHeight", "w-B:requiresSynchronousInitialization", "w-B:autoExposureEnabled:isAutoExposureEnabled", "w-B:reactiveMaskTextureEnabled:isReactiveMaskTextureEnabled", "w-Q:reactiveMaskTextureFormat", "w-B:specularHitDistanceTextureEnabled:isSpecularHitDistanceTextureEnabled", "w-B:denoiseStrengthMaskTextureEnabled:isDenoiseStrengthMaskTextureEnabled", "w-B:transparencyOverlayTextureEnabled:isTransparencyOverlayTextureEnabled", 0};
static const char *const M_MTLFXTemporalDenoisedScalerDescriptor[] = {0};

/* ---------------------------------------------------------------- MetalKit */
cx_class_t MTKMesh_c __asm__("OBJC_CLASS_$_MTKMesh"), MTKMesh_m __asm__("OBJC_METACLASS_$_MTKMesh");
static const char *const P_MTKMesh[] = {"r-o:vertexBuffers", "r-o:vertexDescriptor", "r-o:submeshes", "r-Q:vertexCount", "wco:name", 0};
static const char *const M_MTKMesh[] = {0};
cx_class_t MTKMeshBuffer_c __asm__("OBJC_CLASS_$_MTKMeshBuffer"), MTKMeshBuffer_m __asm__("OBJC_METACLASS_$_MTKMeshBuffer");
static const char *const P_MTKMeshBuffer[] = {"r-Q:length", "r-o:allocator", "r-o:zone", "r-o:buffer", "r-Q:offset", "r-Q:type", 0};
static const char *const M_MTKMeshBuffer[] = {0};
cx_class_t MTKMeshBufferAllocator_c __asm__("OBJC_CLASS_$_MTKMeshBufferAllocator"), MTKMeshBufferAllocator_m __asm__("OBJC_METACLASS_$_MTKMeshBufferAllocator");
static const char *const P_MTKMeshBufferAllocator[] = {"r-o:device", 0};
static const char *const M_MTKMeshBufferAllocator[] = {"-initWithDevice:|o|device", 0};
cx_class_t MTKSubmesh_c __asm__("OBJC_CLASS_$_MTKSubmesh"), MTKSubmesh_m __asm__("OBJC_METACLASS_$_MTKSubmesh");
static const char *const P_MTKSubmesh[] = {"r-Q:primitiveType", "r-Q:indexType", "r-o:indexBuffer", "r-Q:indexCount", "r-o:mesh", "wco:name", 0};
static const char *const M_MTKSubmesh[] = {0};

/* ---------------------------------------------------------------- MetalPerformanceShadersGraph */
cx_class_t MPSGraphObject_c __asm__("OBJC_CLASS_$_MPSGraphObject"), MPSGraphObject_m __asm__("OBJC_METACLASS_$_MPSGraphObject");
static const char *const P_MPSGraphObject[] = {0};
static const char *const M_MPSGraphObject[] = {0};
cx_class_t MPSGraph_c __asm__("OBJC_CLASS_$_MPSGraph"), MPSGraph_m __asm__("OBJC_METACLASS_$_MPSGraph");
static const char *const P_MPSGraph[] = {"w-Q:options", "r-o:placeholderTensors", 0};
static const char *const M_MPSGraph[] = {0};
cx_class_t MPSGraphCompilationDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphCompilationDescriptor"), MPSGraphCompilationDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphCompilationDescriptor");
static const char *const P_MPSGraphCompilationDescriptor[] = {"w-Q:optimizationLevel", "w-B:waitForCompilationCompletion", "w-k:compilationCompletionHandler", "w-Q:optimizationProfile", "w-o:callables", "w-Q:reducedPrecisionFastMath", 0};
static const char *const M_MPSGraphCompilationDescriptor[] = {0};
cx_class_t MPSGraphConvolution2DOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphConvolution2DOpDescriptor"), MPSGraphConvolution2DOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphConvolution2DOpDescriptor");
static const char *const P_MPSGraphConvolution2DOpDescriptor[] = {"w-Q:strideInX", "w-Q:strideInY", "w-Q:dilationRateInX", "w-Q:dilationRateInY", "w-Q:paddingLeft", "w-Q:paddingRight", "w-Q:paddingTop", "w-Q:paddingBottom", "w-Q:paddingStyle", "w-Q:dataLayout", "w-Q:weightsLayout", "w-Q:groups", 0};
static const char *const M_MPSGraphConvolution2DOpDescriptor[] = {0};
cx_class_t MPSGraphConvolution3DOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphConvolution3DOpDescriptor"), MPSGraphConvolution3DOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphConvolution3DOpDescriptor");
static const char *const P_MPSGraphConvolution3DOpDescriptor[] = {"w-Q:strideInX", "w-Q:strideInY", "w-Q:strideInZ", "w-Q:dilationRateInX", "w-Q:dilationRateInY", "w-Q:dilationRateInZ", "w-Q:paddingLeft", "w-Q:paddingRight", "w-Q:paddingTop", "w-Q:paddingBottom", "w-Q:paddingFront", "w-Q:paddingBack", "w-Q:paddingStyle", "w-Q:dataLayout", "w-Q:weightsLayout", "w-Q:groups", 0};
static const char *const M_MPSGraphConvolution3DOpDescriptor[] = {0};
cx_class_t MPSGraphCreateSparseOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphCreateSparseOpDescriptor"), MPSGraphCreateSparseOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphCreateSparseOpDescriptor");
static const char *const P_MPSGraphCreateSparseOpDescriptor[] = {"w-Q:sparseStorageType", "w-Q:dataType", 0};
static const char *const M_MPSGraphCreateSparseOpDescriptor[] = {"+descriptorWithStorageType:dataType:|QQ|sparseStorageType,dataType", 0};
cx_class_t MPSGraphDepthwiseConvolution2DOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphDepthwiseConvolution2DOpDescriptor"), MPSGraphDepthwiseConvolution2DOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphDepthwiseConvolution2DOpDescriptor");
static const char *const P_MPSGraphDepthwiseConvolution2DOpDescriptor[] = {"w-Q:strideInX", "w-Q:strideInY", "w-Q:dilationRateInX", "w-Q:dilationRateInY", "w-Q:paddingLeft", "w-Q:paddingRight", "w-Q:paddingTop", "w-Q:paddingBottom", "w-Q:paddingStyle", "w-Q:dataLayout", "w-Q:weightsLayout", 0};
static const char *const M_MPSGraphDepthwiseConvolution2DOpDescriptor[] = {"+descriptorWithDataLayout:weightsLayout:|QQ|dataLayout,weightsLayout", 0};
cx_class_t MPSGraphDepthwiseConvolution3DOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphDepthwiseConvolution3DOpDescriptor"), MPSGraphDepthwiseConvolution3DOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphDepthwiseConvolution3DOpDescriptor");
static const char *const P_MPSGraphDepthwiseConvolution3DOpDescriptor[] = {"wco:strides", "wco:dilationRates", "wco:paddingValues", "w-Q:paddingStyle", "w-q:channelDimensionIndex", 0};
static const char *const M_MPSGraphDepthwiseConvolution3DOpDescriptor[] = {"+descriptorWithStrides:dilationRates:paddingValues:paddingStyle:|oooQ|strides,dilationRates,paddingValues,paddingStyle", "+descriptorWithPaddingStyle:|Q|paddingStyle", 0};
cx_class_t MPSGraphDevice_c __asm__("OBJC_CLASS_$_MPSGraphDevice"), MPSGraphDevice_m __asm__("OBJC_METACLASS_$_MPSGraphDevice");
static const char *const P_MPSGraphDevice[] = {"r-Q:type", "r-o:metalDevice", 0};
static const char *const M_MPSGraphDevice[] = {"+deviceWithMTLDevice:|o|metalDevice", 0};
cx_class_t MPSGraphExecutable_c __asm__("OBJC_CLASS_$_MPSGraphExecutable"), MPSGraphExecutable_m __asm__("OBJC_METACLASS_$_MPSGraphExecutable");
static const char *const P_MPSGraphExecutable[] = {"w-Q:options", "r-o:feedTensors", "r-o:targetTensors", 0};
static const char *const M_MPSGraphExecutable[] = {"-initWithMPSGraphPackageAtURL:compilationDescriptor:|oo|mpsgraphPackageURL,compilationDescriptor", "-initWithCoreMLPackageAtURL:compilationDescriptor:|oo|coreMLPackageURL,compilationDescriptor", 0};
cx_class_t MPSGraphExecutableExecutionDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphExecutableExecutionDescriptor"), MPSGraphExecutableExecutionDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphExecutableExecutionDescriptor");
static const char *const P_MPSGraphExecutableExecutionDescriptor[] = {"w-k:scheduledHandler", "w-k:completionHandler", "w-B:waitUntilCompleted", 0};
static const char *const M_MPSGraphExecutableExecutionDescriptor[] = {0};
cx_class_t MPSGraphExecutableSerializationDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphExecutableSerializationDescriptor"), MPSGraphExecutableSerializationDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphExecutableSerializationDescriptor");
static const char *const P_MPSGraphExecutableSerializationDescriptor[] = {"w-B:append", "w-Q:deploymentPlatform", "wco:minimumDeploymentTarget", 0};
static const char *const M_MPSGraphExecutableSerializationDescriptor[] = {0};
cx_class_t MPSGraphExecutionDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphExecutionDescriptor"), MPSGraphExecutionDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphExecutionDescriptor");
static const char *const P_MPSGraphExecutionDescriptor[] = {"w-k:scheduledHandler", "w-k:completionHandler", "w-B:waitUntilCompleted", "wco:compilationDescriptor", 0};
static const char *const M_MPSGraphExecutionDescriptor[] = {0};
cx_class_t MPSGraphFFTDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphFFTDescriptor"), MPSGraphFFTDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphFFTDescriptor");
static const char *const P_MPSGraphFFTDescriptor[] = {"w-B:inverse", "w-Q:scalingMode", "w-B:roundToOddHermitean", 0};
static const char *const M_MPSGraphFFTDescriptor[] = {"+descriptor||", 0};
cx_class_t MPSGraphGRUDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphGRUDescriptor"), MPSGraphGRUDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphGRUDescriptor");
static const char *const P_MPSGraphGRUDescriptor[] = {"w-B:reverse", "w-B:bidirectional", "w-B:training", "w-B:resetGateFirst", "w-B:resetAfter", "w-B:flipZ", "w-Q:updateGateActivation", "w-Q:resetGateActivation", "w-Q:outputGateActivation", 0};
static const char *const M_MPSGraphGRUDescriptor[] = {"+descriptor||", 0};
cx_class_t MPSGraphImToColOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphImToColOpDescriptor"), MPSGraphImToColOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphImToColOpDescriptor");
static const char *const P_MPSGraphImToColOpDescriptor[] = {"w-Q:kernelWidth", "w-Q:kernelHeight", "w-Q:strideInX", "w-Q:strideInY", "w-Q:dilationRateInX", "w-Q:dilationRateInY", "w-Q:paddingLeft", "w-Q:paddingRight", "w-Q:paddingTop", "w-Q:paddingBottom", "w-Q:dataLayout", 0};
static const char *const M_MPSGraphImToColOpDescriptor[] = {0};
cx_class_t MPSGraphLSTMDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphLSTMDescriptor"), MPSGraphLSTMDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphLSTMDescriptor");
static const char *const P_MPSGraphLSTMDescriptor[] = {"w-B:reverse", "w-B:bidirectional", "w-B:produceCell", "w-B:training", "w-B:forgetGateLast", "w-Q:inputGateActivation", "w-Q:forgetGateActivation", "w-Q:cellGateActivation", "w-Q:outputGateActivation", "w-Q:activation", 0};
static const char *const M_MPSGraphLSTMDescriptor[] = {"+descriptor||", 0};
cx_class_t MPSGraphOperation_c __asm__("OBJC_CLASS_$_MPSGraphOperation"), MPSGraphOperation_m __asm__("OBJC_METACLASS_$_MPSGraphOperation");
static const char *const P_MPSGraphOperation[] = {"r-o:inputTensors", "r-o:outputTensors", "r-o:controlDependencies", "r-o:graph", "r-o:name", 0};
static const char *const M_MPSGraphOperation[] = {0};
cx_class_t MPSGraphPooling2DOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphPooling2DOpDescriptor"), MPSGraphPooling2DOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphPooling2DOpDescriptor");
static const char *const P_MPSGraphPooling2DOpDescriptor[] = {"w-Q:kernelWidth", "w-Q:kernelHeight", "w-Q:strideInX", "w-Q:strideInY", "w-Q:dilationRateInX", "w-Q:dilationRateInY", "w-Q:paddingLeft", "w-Q:paddingRight", "w-Q:paddingTop", "w-Q:paddingBottom", "w-Q:paddingStyle", "w-Q:dataLayout", "w-Q:returnIndicesMode", "w-Q:returnIndicesDataType", "w-B:ceilMode", "w-B:includeZeroPadToAverage", 0};
static const char *const M_MPSGraphPooling2DOpDescriptor[] = {0};
cx_class_t MPSGraphPooling4DOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphPooling4DOpDescriptor"), MPSGraphPooling4DOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphPooling4DOpDescriptor");
static const char *const P_MPSGraphPooling4DOpDescriptor[] = {"wco:kernelSizes", "wco:strides", "wco:dilationRates", "wco:paddingValues", "w-Q:paddingStyle", "w-B:ceilMode", "w-B:includeZeroPadToAverage", "w-Q:returnIndicesMode", "w-Q:returnIndicesDataType", 0};
static const char *const M_MPSGraphPooling4DOpDescriptor[] = {"+descriptorWithKernelSizes:paddingStyle:|oQ|kernelSizes,paddingStyle", 0};
cx_class_t MPSGraphRandomOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphRandomOpDescriptor"), MPSGraphRandomOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphRandomOpDescriptor");
static const char *const P_MPSGraphRandomOpDescriptor[] = {"w-Q:distribution", "w-Q:dataType", "w-f:min", "w-f:max", "w-q:minInteger", "w-q:maxInteger", "w-f:mean", "w-f:standardDeviation", "w-Q:samplingMethod", 0};
static const char *const M_MPSGraphRandomOpDescriptor[] = {"+descriptorWithDistribution:dataType:|QQ|distribution,dataType", 0};
cx_class_t MPSGraphSDPADescriptor_c __asm__("OBJC_CLASS_$_MPSGraphSDPADescriptor"), MPSGraphSDPADescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphSDPADescriptor");
static const char *const P_MPSGraphSDPADescriptor[] = {"w-f:scale", "w-o:maskTensor", "w-B:isCausal", "w-o:sinksTensor", 0};
static const char *const M_MPSGraphSDPADescriptor[] = {"+descriptorWithScale:|f|scale", 0};
cx_class_t MPSGraphType_c __asm__("OBJC_CLASS_$_MPSGraphType"), MPSGraphType_m __asm__("OBJC_METACLASS_$_MPSGraphType");
static const char *const P_MPSGraphType[] = {0};
static const char *const M_MPSGraphType[] = {0};
cx_class_t MPSGraphShapedType_c __asm__("OBJC_CLASS_$_MPSGraphShapedType"), MPSGraphShapedType_m __asm__("OBJC_METACLASS_$_MPSGraphShapedType");
static const char *const P_MPSGraphShapedType[] = {"wco:shape", "w-Q:dataType", 0};
static const char *const M_MPSGraphShapedType[] = {"-initWithShape:dataType:|oQ|shape,dataType", 0};
cx_class_t MPSGraphSingleGateRNNDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphSingleGateRNNDescriptor"), MPSGraphSingleGateRNNDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphSingleGateRNNDescriptor");
static const char *const P_MPSGraphSingleGateRNNDescriptor[] = {"w-B:reverse", "w-B:bidirectional", "w-B:training", "w-Q:activation", 0};
static const char *const M_MPSGraphSingleGateRNNDescriptor[] = {"+descriptor||", 0};
cx_class_t MPSGraphStencilOpDescriptor_c __asm__("OBJC_CLASS_$_MPSGraphStencilOpDescriptor"), MPSGraphStencilOpDescriptor_m __asm__("OBJC_METACLASS_$_MPSGraphStencilOpDescriptor");
static const char *const P_MPSGraphStencilOpDescriptor[] = {"w-Q:reductionMode", "wco:offsets", "wco:strides", "wco:dilationRates", "wco:explicitPadding", "w-q:boundaryMode", "w-Q:paddingStyle", "w-f:paddingConstant", 0};
static const char *const M_MPSGraphStencilOpDescriptor[] = {"+descriptorWithOffsets:explicitPadding:|oo|offsets,explicitPadding", "+descriptorWithExplicitPadding:|o|explicitPadding", "+descriptorWithPaddingStyle:|Q|paddingStyle", 0};
cx_class_t MPSGraphTensor_c __asm__("OBJC_CLASS_$_MPSGraphTensor"), MPSGraphTensor_m __asm__("OBJC_METACLASS_$_MPSGraphTensor");
static const char *const P_MPSGraphTensor[] = {"rco:shape", "r-Q:dataType", "r-o:operation", 0};
static const char *const M_MPSGraphTensor[] = {0};
cx_class_t MPSGraphTensorData_c __asm__("OBJC_CLASS_$_MPSGraphTensorData"), MPSGraphTensorData_m __asm__("OBJC_METACLASS_$_MPSGraphTensorData");
static const char *const P_MPSGraphTensorData[] = {"rco:shape", "r-Q:dataType", "r-o:device", 0};
static const char *const M_MPSGraphTensorData[] = {"-initWithDevice:data:shape:dataType:|oooQ|device,data,shape,dataType", "-initWithMTLBuffer:shape:dataType:|ooQ|buffer,shape,dataType", "-initWithMTLBuffer:shape:dataType:rowBytes:|ooQQ|buffer,shape,dataType,rowBytes", "-initWithMPSMatrix:|o|matrix", "-initWithMPSMatrix:rank:|oQ|matrix,rank", "-initWithMPSVector:|o|vector", "-initWithMPSVector:rank:|oQ|vector,rank", "-initWithMPSNDArray:|o|ndarray", "-initWithMPSImageBatch:|o|imageBatch", "-initWithMTLTensor:|o|tensor", 0};
cx_class_t MPSGraphVariableOp_c __asm__("OBJC_CLASS_$_MPSGraphVariableOp"), MPSGraphVariableOp_m __asm__("OBJC_METACLASS_$_MPSGraphVariableOp");
static const char *const P_MPSGraphVariableOp[] = {"r-o:shape", "r-Q:dataType", 0};
static const char *const M_MPSGraphVariableOp[] = {0};

/* ---------------------------------------------------------------- MetricKit */
cx_class_t MXMetric_c __asm__("OBJC_CLASS_$_MXMetric"), MXMetric_m __asm__("OBJC_METACLASS_$_MXMetric");
static const char *const P_MXMetric[] = {0};
static const char *const M_MXMetric[] = {0};
cx_class_t MXAnimationMetric_c __asm__("OBJC_CLASS_$_MXAnimationMetric"), MXAnimationMetric_m __asm__("OBJC_METACLASS_$_MXAnimationMetric");
static const char *const P_MXAnimationMetric[] = {"r-o:scrollHitchTimeRatio", "r-o:hitchTimeRatio", 0};
static const char *const M_MXAnimationMetric[] = {0};
cx_class_t MXAppExitMetric_c __asm__("OBJC_CLASS_$_MXAppExitMetric"), MXAppExitMetric_m __asm__("OBJC_METACLASS_$_MXAppExitMetric");
static const char *const P_MXAppExitMetric[] = {"r-o:foregroundExitData", "r-o:backgroundExitData", 0};
static const char *const M_MXAppExitMetric[] = {0};
cx_class_t MXAppLaunchDiagnostic_c __asm__("OBJC_CLASS_$_MXAppLaunchDiagnostic"), MXAppLaunchDiagnostic_m __asm__("OBJC_METACLASS_$_MXAppLaunchDiagnostic");
static const char *const P_MXAppLaunchDiagnostic[] = {"r-o:callStackTree", "r-o:launchDuration", 0};
static const char *const M_MXAppLaunchDiagnostic[] = {0};
cx_class_t MXAppLaunchMetric_c __asm__("OBJC_CLASS_$_MXAppLaunchMetric"), MXAppLaunchMetric_m __asm__("OBJC_METACLASS_$_MXAppLaunchMetric");
static const char *const P_MXAppLaunchMetric[] = {"r-o:histogrammedTimeToFirstDraw", "r-o:histogrammedApplicationResumeTime", "r-o:histogrammedOptimizedTimeToFirstDraw", "r-o:histogrammedExtendedLaunch", 0};
static const char *const M_MXAppLaunchMetric[] = {0};
cx_class_t MXAppResponsivenessMetric_c __asm__("OBJC_CLASS_$_MXAppResponsivenessMetric"), MXAppResponsivenessMetric_m __asm__("OBJC_METACLASS_$_MXAppResponsivenessMetric");
static const char *const P_MXAppResponsivenessMetric[] = {"r-o:histogrammedApplicationHangTime", 0};
static const char *const M_MXAppResponsivenessMetric[] = {0};
cx_class_t MXAppRunTimeMetric_c __asm__("OBJC_CLASS_$_MXAppRunTimeMetric"), MXAppRunTimeMetric_m __asm__("OBJC_METACLASS_$_MXAppRunTimeMetric");
static const char *const P_MXAppRunTimeMetric[] = {"r-o:cumulativeForegroundTime", "r-o:cumulativeBackgroundTime", "r-o:cumulativeBackgroundAudioTime", "r-o:cumulativeBackgroundLocationTime", 0};
static const char *const M_MXAppRunTimeMetric[] = {0};
cx_class_t MXAverage_c __asm__("OBJC_CLASS_$_MXAverage"), MXAverage_m __asm__("OBJC_METACLASS_$_MXAverage");
static const char *const P_MXAverage[] = {"r-o:averageMeasurement", "r-q:sampleCount", "r-d:standardDeviation", 0};
static const char *const M_MXAverage[] = {0};
cx_class_t MXBackgroundExitData_c __asm__("OBJC_CLASS_$_MXBackgroundExitData"), MXBackgroundExitData_m __asm__("OBJC_METACLASS_$_MXBackgroundExitData");
static const char *const P_MXBackgroundExitData[] = {"r-Q:cumulativeNormalAppExitCount", "r-Q:cumulativeMemoryResourceLimitExitCount", "r-Q:cumulativeCPUResourceLimitExitCount", "r-Q:cumulativeMemoryPressureExitCount", "r-Q:cumulativeBadAccessExitCount", "r-Q:cumulativeAbnormalExitCount", "r-Q:cumulativeIllegalInstructionExitCount", "r-Q:cumulativeAppWatchdogExitCount", "r-Q:cumulativeSuspendedWithLockedFileExitCount", "r-Q:cumulativeBackgroundTaskAssertionTimeoutExitCount", 0};
static const char *const M_MXBackgroundExitData[] = {0};
cx_class_t MXCPUMetric_c __asm__("OBJC_CLASS_$_MXCPUMetric"), MXCPUMetric_m __asm__("OBJC_METACLASS_$_MXCPUMetric");
static const char *const P_MXCPUMetric[] = {"r-o:cumulativeCPUTime", "r-o:cumulativeCPUInstructions", 0};
static const char *const M_MXCPUMetric[] = {0};
cx_class_t MXCallStackTree_c __asm__("OBJC_CLASS_$_MXCallStackTree"), MXCallStackTree_m __asm__("OBJC_METACLASS_$_MXCallStackTree");
static const char *const P_MXCallStackTree[] = {0};
static const char *const M_MXCallStackTree[] = {0};
cx_class_t MXCellularConditionMetric_c __asm__("OBJC_CLASS_$_MXCellularConditionMetric"), MXCellularConditionMetric_m __asm__("OBJC_METACLASS_$_MXCellularConditionMetric");
static const char *const P_MXCellularConditionMetric[] = {"r-o:histogrammedCellularConditionTime", 0};
static const char *const M_MXCellularConditionMetric[] = {0};
cx_class_t MXCrashDiagnosticObjectiveCExceptionReason_c __asm__("OBJC_CLASS_$_MXCrashDiagnosticObjectiveCExceptionReason"), MXCrashDiagnosticObjectiveCExceptionReason_m __asm__("OBJC_METACLASS_$_MXCrashDiagnosticObjectiveCExceptionReason");
static const char *const P_MXCrashDiagnosticObjectiveCExceptionReason[] = {"rco:composedMessage", "rco:formatString", "rco:arguments", "rco:exceptionType", "rco:className", "rco:exceptionName", 0};
static const char *const M_MXCrashDiagnosticObjectiveCExceptionReason[] = {0};
cx_class_t MXDiskIOMetric_c __asm__("OBJC_CLASS_$_MXDiskIOMetric"), MXDiskIOMetric_m __asm__("OBJC_METACLASS_$_MXDiskIOMetric");
static const char *const P_MXDiskIOMetric[] = {"r-o:cumulativeLogicalWrites", 0};
static const char *const M_MXDiskIOMetric[] = {0};
cx_class_t MXDiskSpaceUsageMetric_c __asm__("OBJC_CLASS_$_MXDiskSpaceUsageMetric"), MXDiskSpaceUsageMetric_m __asm__("OBJC_METACLASS_$_MXDiskSpaceUsageMetric");
static const char *const P_MXDiskSpaceUsageMetric[] = {"r-o:totalBinaryFileSize", "r-q:totalBinaryFileCount", "r-o:totalDataFileSize", "r-q:totalDataFileCount", "r-o:totalCacheFolderSize", "r-o:totalCloneSize", "r-o:totalDiskSpaceUsedSize", "r-o:totalDiskSpaceCapacity", 0};
static const char *const M_MXDiskSpaceUsageMetric[] = {0};
cx_class_t MXDisplayMetric_c __asm__("OBJC_CLASS_$_MXDisplayMetric"), MXDisplayMetric_m __asm__("OBJC_METACLASS_$_MXDisplayMetric");
static const char *const P_MXDisplayMetric[] = {"r-o:averagePixelLuminance", 0};
static const char *const M_MXDisplayMetric[] = {0};
cx_class_t MXForegroundExitData_c __asm__("OBJC_CLASS_$_MXForegroundExitData"), MXForegroundExitData_m __asm__("OBJC_METACLASS_$_MXForegroundExitData");
static const char *const P_MXForegroundExitData[] = {"r-Q:cumulativeNormalAppExitCount", "r-Q:cumulativeMemoryResourceLimitExitCount", "r-Q:cumulativeBadAccessExitCount", "r-Q:cumulativeAbnormalExitCount", "r-Q:cumulativeIllegalInstructionExitCount", "r-Q:cumulativeAppWatchdogExitCount", 0};
static const char *const M_MXForegroundExitData[] = {0};
cx_class_t MXGPUMetric_c __asm__("OBJC_CLASS_$_MXGPUMetric"), MXGPUMetric_m __asm__("OBJC_METACLASS_$_MXGPUMetric");
static const char *const P_MXGPUMetric[] = {"r-o:cumulativeGPUTime", 0};
static const char *const M_MXGPUMetric[] = {0};
cx_class_t MXHistogram_c __asm__("OBJC_CLASS_$_MXHistogram"), MXHistogram_m __asm__("OBJC_METACLASS_$_MXHistogram");
static const char *const P_MXHistogram[] = {"r-Q:totalBucketCount", "r-o:bucketEnumerator", 0};
static const char *const M_MXHistogram[] = {0};
cx_class_t MXLocationActivityMetric_c __asm__("OBJC_CLASS_$_MXLocationActivityMetric"), MXLocationActivityMetric_m __asm__("OBJC_METACLASS_$_MXLocationActivityMetric");
static const char *const P_MXLocationActivityMetric[] = {"r-o:cumulativeBestAccuracyTime", "r-o:cumulativeBestAccuracyForNavigationTime", "r-o:cumulativeNearestTenMetersAccuracyTime", "r-o:cumulativeHundredMetersAccuracyTime", "r-o:cumulativeKilometerAccuracyTime", "r-o:cumulativeThreeKilometersAccuracyTime", 0};
static const char *const M_MXLocationActivityMetric[] = {0};
cx_class_t MXMemoryMetric_c __asm__("OBJC_CLASS_$_MXMemoryMetric"), MXMemoryMetric_m __asm__("OBJC_METACLASS_$_MXMemoryMetric");
static const char *const P_MXMemoryMetric[] = {"r-o:peakMemoryUsage", "r-o:averageSuspendedMemory", 0};
static const char *const M_MXMemoryMetric[] = {0};
cx_class_t MXMetaData_c __asm__("OBJC_CLASS_$_MXMetaData"), MXMetaData_m __asm__("OBJC_METACLASS_$_MXMetaData");
static const char *const P_MXMetaData[] = {"r-o:regionFormat", "r-o:osVersion", "r-o:deviceType", "r-o:applicationBuildVersion", "r-o:platformArchitecture", "r-B:lowPowerModeEnabled", "r-B:isTestFlightApp", "r-o:bundleIdentifier", 0};
static const char *const M_MXMetaData[] = {0};
cx_class_t MXNetworkTransferMetric_c __asm__("OBJC_CLASS_$_MXNetworkTransferMetric"), MXNetworkTransferMetric_m __asm__("OBJC_METACLASS_$_MXNetworkTransferMetric");
static const char *const P_MXNetworkTransferMetric[] = {"r-o:cumulativeWifiUpload", "r-o:cumulativeWifiDownload", "r-o:cumulativeCellularUpload", "r-o:cumulativeCellularDownload", 0};
static const char *const M_MXNetworkTransferMetric[] = {0};
cx_class_t MXSignpostIntervalData_c __asm__("OBJC_CLASS_$_MXSignpostIntervalData"), MXSignpostIntervalData_m __asm__("OBJC_METACLASS_$_MXSignpostIntervalData");
static const char *const P_MXSignpostIntervalData[] = {"r-o:histogrammedSignpostDuration", "r-o:cumulativeCPUTime", "r-o:averageMemory", "r-o:cumulativeLogicalWrites", "r-o:cumulativeHitchTimeRatio", 0};
static const char *const M_MXSignpostIntervalData[] = {0};
cx_class_t MXSignpostMetric_c __asm__("OBJC_CLASS_$_MXSignpostMetric"), MXSignpostMetric_m __asm__("OBJC_METACLASS_$_MXSignpostMetric");
static const char *const P_MXSignpostMetric[] = {"r-o:signpostName", "r-o:signpostCategory", "r-o:signpostIntervalData", "r-Q:totalCount", 0};
static const char *const M_MXSignpostMetric[] = {0};
cx_class_t MXSignpostRecord_c __asm__("OBJC_CLASS_$_MXSignpostRecord"), MXSignpostRecord_m __asm__("OBJC_METACLASS_$_MXSignpostRecord");
static const char *const P_MXSignpostRecord[] = {"rco:subsystem", "rco:category", "rco:name", "rco:beginTimeStamp", "rco:endTimeStamp", "rco:duration", "r-B:isInterval", 0};
static const char *const M_MXSignpostRecord[] = {0};
cx_class_t MXUnitAveragePixelLuminance_c __asm__("OBJC_CLASS_$_MXUnitAveragePixelLuminance"), MXUnitAveragePixelLuminance_m __asm__("OBJC_METACLASS_$_MXUnitAveragePixelLuminance");
static const char *const P_MXUnitAveragePixelLuminance[] = {0};
static const char *const M_MXUnitAveragePixelLuminance[] = {0};
cx_class_t MXUnitSignalBars_c __asm__("OBJC_CLASS_$_MXUnitSignalBars"), MXUnitSignalBars_m __asm__("OBJC_METACLASS_$_MXUnitSignalBars");
static const char *const P_MXUnitSignalBars[] = {0};
static const char *const M_MXUnitSignalBars[] = {0};

/* ---------------------------------------------------------------- ModelIO */
cx_class_t MDLAnimatedValue_c __asm__("OBJC_CLASS_$_MDLAnimatedValue"), MDLAnimatedValue_m __asm__("OBJC_METACLASS_$_MDLAnimatedValue");
static const char *const P_MDLAnimatedValue[] = {"r-Q:precision", "r-Q:timeSampleCount", "r-d:minimumTime", "r-d:maximumTime", "w-Q:interpolation", "r-o:keyTimes", 0};
static const char *const M_MDLAnimatedValue[] = {0};
cx_class_t MDLAnimatedMatrix4x4_c __asm__("OBJC_CLASS_$_MDLAnimatedMatrix4x4"), MDLAnimatedMatrix4x4_m __asm__("OBJC_METACLASS_$_MDLAnimatedMatrix4x4");
static const char *const P_MDLAnimatedMatrix4x4[] = {0};
static const char *const M_MDLAnimatedMatrix4x4[] = {0};
cx_class_t MDLAnimatedQuaternion_c __asm__("OBJC_CLASS_$_MDLAnimatedQuaternion"), MDLAnimatedQuaternion_m __asm__("OBJC_METACLASS_$_MDLAnimatedQuaternion");
static const char *const P_MDLAnimatedQuaternion[] = {0};
static const char *const M_MDLAnimatedQuaternion[] = {0};
cx_class_t MDLAnimatedQuaternionArray_c __asm__("OBJC_CLASS_$_MDLAnimatedQuaternionArray"), MDLAnimatedQuaternionArray_m __asm__("OBJC_METACLASS_$_MDLAnimatedQuaternionArray");
static const char *const P_MDLAnimatedQuaternionArray[] = {"r-Q:elementCount", 0};
static const char *const M_MDLAnimatedQuaternionArray[] = {"-initWithElementCount:|Q|arrayElementCount", 0};
cx_class_t MDLAnimatedScalar_c __asm__("OBJC_CLASS_$_MDLAnimatedScalar"), MDLAnimatedScalar_m __asm__("OBJC_METACLASS_$_MDLAnimatedScalar");
static const char *const P_MDLAnimatedScalar[] = {0};
static const char *const M_MDLAnimatedScalar[] = {0};
cx_class_t MDLAnimatedScalarArray_c __asm__("OBJC_CLASS_$_MDLAnimatedScalarArray"), MDLAnimatedScalarArray_m __asm__("OBJC_METACLASS_$_MDLAnimatedScalarArray");
static const char *const P_MDLAnimatedScalarArray[] = {"r-Q:elementCount", 0};
static const char *const M_MDLAnimatedScalarArray[] = {"-initWithElementCount:|Q|arrayElementCount", 0};
cx_class_t MDLAnimatedVector2_c __asm__("OBJC_CLASS_$_MDLAnimatedVector2"), MDLAnimatedVector2_m __asm__("OBJC_METACLASS_$_MDLAnimatedVector2");
static const char *const P_MDLAnimatedVector2[] = {0};
static const char *const M_MDLAnimatedVector2[] = {0};
cx_class_t MDLAnimatedVector3_c __asm__("OBJC_CLASS_$_MDLAnimatedVector3"), MDLAnimatedVector3_m __asm__("OBJC_METACLASS_$_MDLAnimatedVector3");
static const char *const P_MDLAnimatedVector3[] = {0};
static const char *const M_MDLAnimatedVector3[] = {0};
cx_class_t MDLAnimatedVector3Array_c __asm__("OBJC_CLASS_$_MDLAnimatedVector3Array"), MDLAnimatedVector3Array_m __asm__("OBJC_METACLASS_$_MDLAnimatedVector3Array");
static const char *const P_MDLAnimatedVector3Array[] = {"r-Q:elementCount", 0};
static const char *const M_MDLAnimatedVector3Array[] = {"-initWithElementCount:|Q|arrayElementCount", 0};
cx_class_t MDLAnimatedVector4_c __asm__("OBJC_CLASS_$_MDLAnimatedVector4"), MDLAnimatedVector4_m __asm__("OBJC_METACLASS_$_MDLAnimatedVector4");
static const char *const P_MDLAnimatedVector4[] = {0};
static const char *const M_MDLAnimatedVector4[] = {0};
cx_class_t MDLAnimationBindComponent_c __asm__("OBJC_CLASS_$_MDLAnimationBindComponent"), MDLAnimationBindComponent_m __asm__("OBJC_METACLASS_$_MDLAnimationBindComponent");
static const char *const P_MDLAnimationBindComponent[] = {"w-o:skeleton", "w-o:jointAnimation", "w-o:jointPaths", 0};
static const char *const M_MDLAnimationBindComponent[] = {0};
cx_class_t MDLLight_c __asm__("OBJC_CLASS_$_MDLLight"), MDLLight_m __asm__("OBJC_METACLASS_$_MDLLight");
static const char *const P_MDLLight[] = {"w-Q:lightType", "wco:colorSpace", 0};
static const char *const M_MDLLight[] = {0};
cx_class_t MDLPhysicallyPlausibleLight_c __asm__("OBJC_CLASS_$_MDLPhysicallyPlausibleLight"), MDLPhysicallyPlausibleLight_m __asm__("OBJC_METACLASS_$_MDLPhysicallyPlausibleLight");
static const char *const P_MDLPhysicallyPlausibleLight[] = {"w-f:lumens", "w-f:innerConeAngle", "w-f:outerConeAngle", "w-f:attenuationStartDistance", "w-f:attenuationEndDistance", 0};
static const char *const M_MDLPhysicallyPlausibleLight[] = {0};
cx_class_t MDLAreaLight_c __asm__("OBJC_CLASS_$_MDLAreaLight"), MDLAreaLight_m __asm__("OBJC_METACLASS_$_MDLAreaLight");
static const char *const P_MDLAreaLight[] = {"w-f:areaRadius", "w-f:aspect", 0};
static const char *const M_MDLAreaLight[] = {0};
cx_class_t MDLBundleAssetResolver_c __asm__("OBJC_CLASS_$_MDLBundleAssetResolver"), MDLBundleAssetResolver_m __asm__("OBJC_METACLASS_$_MDLBundleAssetResolver");
static const char *const P_MDLBundleAssetResolver[] = {"wco:path", 0};
static const char *const M_MDLBundleAssetResolver[] = {"-initWithBundle:|o|path", 0};
cx_class_t MDLCamera_c __asm__("OBJC_CLASS_$_MDLCamera"), MDLCamera_m __asm__("OBJC_METACLASS_$_MDLCamera");
static const char *const P_MDLCamera[] = {"w-Q:projection", "w-f:nearVisibilityDistance", "w-f:farVisibilityDistance", "w-f:worldToMetersConversionScale", "w-f:barrelDistortion", "w-f:fisheyeDistortion", "w-f:opticalVignetting", "w-f:chromaticAberration", "w-f:focalLength", "w-f:focusDistance", "w-f:fieldOfView", "w-f:fStop", "w-Q:apertureBladeCount", "w-f:maximumCircleOfConfusion", "w-d:shutterOpenInterval", "w-f:sensorVerticalAperture", "w-f:sensorAspect", "w-f:flash", "w-f:exposure", 0};
static const char *const M_MDLCamera[] = {0};
cx_class_t MDLTexture_c __asm__("OBJC_CLASS_$_MDLTexture"), MDLTexture_m __asm__("OBJC_METACLASS_$_MDLTexture");
static const char *const P_MDLTexture[] = {"r-q:rowStride", "r-Q:channelCount", "r-Q:mipLevelCount", "r-q:channelEncoding", "w-B:isCube", "w-B:hasAlphaValues", 0};
static const char *const M_MDLTexture[] = {"+textureNamed:|o|name", "+textureNamed:bundle:|oo|name,bundleOrNil", "+textureNamed:assetResolver:|oo|name,resolver", "+textureCubeWithImagesNamed:|o|names", "+textureCubeWithImagesNamed:bundle:|oo|names,bundleOrNil", 0};
cx_class_t MDLCheckerboardTexture_c __asm__("OBJC_CLASS_$_MDLCheckerboardTexture"), MDLCheckerboardTexture_m __asm__("OBJC_METACLASS_$_MDLCheckerboardTexture");
static const char *const P_MDLCheckerboardTexture[] = {"w-f:divisions", 0};
static const char *const M_MDLCheckerboardTexture[] = {0};
cx_class_t MDLColorSwatchTexture_c __asm__("OBJC_CLASS_$_MDLColorSwatchTexture"), MDLColorSwatchTexture_m __asm__("OBJC_METACLASS_$_MDLColorSwatchTexture");
static const char *const P_MDLColorSwatchTexture[] = {0};
static const char *const M_MDLColorSwatchTexture[] = {0};
cx_class_t MDLLightProbe_c __asm__("OBJC_CLASS_$_MDLLightProbe"), MDLLightProbe_m __asm__("OBJC_METACLASS_$_MDLLightProbe");
static const char *const P_MDLLightProbe[] = {"r-o:reflectiveTexture", "r-o:irradianceTexture", "r-Q:sphericalHarmonicsLevel", "rco:sphericalHarmonicsCoefficients", 0};
static const char *const M_MDLLightProbe[] = {"-initWithReflectiveTexture:irradianceTexture:|oo|reflectiveTexture,irradianceTexture", 0};
cx_class_t MDLMaterial_c __asm__("OBJC_CLASS_$_MDLMaterial"), MDLMaterial_m __asm__("OBJC_METACLASS_$_MDLMaterial");
static const char *const P_MDLMaterial[] = {"r-o:scatteringFunction", "wco:name", "w-o:baseMaterial", "r-Q:count", "w-Q:materialFace", 0};
static const char *const M_MDLMaterial[] = {"-initWithName:scatteringFunction:|oo|name,scatteringFunction", 0};
cx_class_t MDLMaterialProperty_c __asm__("OBJC_CLASS_$_MDLMaterialProperty"), MDLMaterialProperty_m __asm__("OBJC_METACLASS_$_MDLMaterialProperty");
static const char *const P_MDLMaterialProperty[] = {"w-Q:semantic", "w-Q:type", "wco:name", "wco:stringValue", "wco:URLValue", "w-o:textureSamplerValue", "w-f:floatValue", "w-f:float3Value", "w-f:luminance", 0};
static const char *const M_MDLMaterialProperty[] = {"-initWithName:semantic:|oQ|name,semantic", "-initWithName:semantic:float:|oQf|name,semantic,value", "-initWithName:semantic:float3:|oQf|name,semantic,value", "-initWithName:semantic:URL:|oQo|name,semantic,URL", "-initWithName:semantic:string:|oQo|name,semantic,string", "-initWithName:semantic:textureSampler:|oQo|name,semantic,textureSampler", 0};
cx_class_t MDLMaterialPropertyConnection_c __asm__("OBJC_CLASS_$_MDLMaterialPropertyConnection"), MDLMaterialPropertyConnection_m __asm__("OBJC_METACLASS_$_MDLMaterialPropertyConnection");
static const char *const P_MDLMaterialPropertyConnection[] = {"r-o:output", "r-o:input", 0};
static const char *const M_MDLMaterialPropertyConnection[] = {"-initWithOutput:input:|oo|output,input", 0};
cx_class_t MDLMaterialPropertyNode_c __asm__("OBJC_CLASS_$_MDLMaterialPropertyNode"), MDLMaterialPropertyNode_m __asm__("OBJC_METACLASS_$_MDLMaterialPropertyNode");
static const char *const P_MDLMaterialPropertyNode[] = {"w-k:evaluationFunction", "r-o:inputs", "r-o:outputs", 0};
static const char *const M_MDLMaterialPropertyNode[] = {"-initWithInputs:outputs:evaluationFunction:|ook|inputs,outputs,function", 0};
cx_class_t MDLMaterialPropertyGraph_c __asm__("OBJC_CLASS_$_MDLMaterialPropertyGraph"), MDLMaterialPropertyGraph_m __asm__("OBJC_METACLASS_$_MDLMaterialPropertyGraph");
static const char *const P_MDLMaterialPropertyGraph[] = {"r-o:nodes", "r-o:connections", 0};
static const char *const M_MDLMaterialPropertyGraph[] = {"-initWithNodes:connections:|oo|nodes,connections", 0};
cx_class_t MDLMatrix4x4Array_c __asm__("OBJC_CLASS_$_MDLMatrix4x4Array"), MDLMatrix4x4Array_m __asm__("OBJC_METACLASS_$_MDLMatrix4x4Array");
static const char *const P_MDLMatrix4x4Array[] = {"r-Q:elementCount", "r-Q:precision", 0};
static const char *const M_MDLMatrix4x4Array[] = {"-initWithElementCount:|Q|arrayElementCount", 0};
cx_class_t MDLMeshBufferData_c __asm__("OBJC_CLASS_$_MDLMeshBufferData"), MDLMeshBufferData_m __asm__("OBJC_METACLASS_$_MDLMeshBufferData");
static const char *const P_MDLMeshBufferData[] = {"r-o:data", 0};
static const char *const M_MDLMeshBufferData[] = {"-initWithType:length:|QQ|type,length", "-initWithType:data:|Qo|type,data", 0};
cx_class_t MDLMeshBufferDataAllocator_c __asm__("OBJC_CLASS_$_MDLMeshBufferDataAllocator"), MDLMeshBufferDataAllocator_m __asm__("OBJC_METACLASS_$_MDLMeshBufferDataAllocator");
static const char *const P_MDLMeshBufferDataAllocator[] = {0};
static const char *const M_MDLMeshBufferDataAllocator[] = {0};
cx_class_t MDLMeshBufferMap_c __asm__("OBJC_CLASS_$_MDLMeshBufferMap"), MDLMeshBufferMap_m __asm__("OBJC_METACLASS_$_MDLMeshBufferMap");
static const char *const P_MDLMeshBufferMap[] = {0};
static const char *const M_MDLMeshBufferMap[] = {0};
cx_class_t MDLMeshBufferZoneDefault_c __asm__("OBJC_CLASS_$_MDLMeshBufferZoneDefault"), MDLMeshBufferZoneDefault_m __asm__("OBJC_METACLASS_$_MDLMeshBufferZoneDefault");
static const char *const P_MDLMeshBufferZoneDefault[] = {"r-Q:capacity", "r-o:allocator", 0};
static const char *const M_MDLMeshBufferZoneDefault[] = {0};
cx_class_t MDLNoiseTexture_c __asm__("OBJC_CLASS_$_MDLNoiseTexture"), MDLNoiseTexture_m __asm__("OBJC_METACLASS_$_MDLNoiseTexture");
static const char *const P_MDLNoiseTexture[] = {0};
static const char *const M_MDLNoiseTexture[] = {0};
cx_class_t MDLNormalMapTexture_c __asm__("OBJC_CLASS_$_MDLNormalMapTexture"), MDLNormalMapTexture_m __asm__("OBJC_METACLASS_$_MDLNormalMapTexture");
static const char *const P_MDLNormalMapTexture[] = {0};
static const char *const M_MDLNormalMapTexture[] = {"-initByGeneratingNormalMapWithTexture:name:smoothness:contrast:|ooff|sourceTexture,name,smoothness,contrast", 0};
cx_class_t MDLObjectContainer_c __asm__("OBJC_CLASS_$_MDLObjectContainer"), MDLObjectContainer_m __asm__("OBJC_METACLASS_$_MDLObjectContainer");
static const char *const P_MDLObjectContainer[] = {0};
static const char *const M_MDLObjectContainer[] = {0};
cx_class_t MDLPackedJointAnimation_c __asm__("OBJC_CLASS_$_MDLPackedJointAnimation"), MDLPackedJointAnimation_m __asm__("OBJC_METACLASS_$_MDLPackedJointAnimation");
static const char *const P_MDLPackedJointAnimation[] = {"r-o:jointPaths", "r-o:translations", "r-o:rotations", "r-o:scales", 0};
static const char *const M_MDLPackedJointAnimation[] = {"-initWithName:jointPaths:|oo|name,jointPaths", 0};
cx_class_t MDLPathAssetResolver_c __asm__("OBJC_CLASS_$_MDLPathAssetResolver"), MDLPathAssetResolver_m __asm__("OBJC_METACLASS_$_MDLPathAssetResolver");
static const char *const P_MDLPathAssetResolver[] = {"wco:path", 0};
static const char *const M_MDLPathAssetResolver[] = {"-initWithPath:|o|path", 0};
cx_class_t MDLPhotometricLight_c __asm__("OBJC_CLASS_$_MDLPhotometricLight"), MDLPhotometricLight_m __asm__("OBJC_METACLASS_$_MDLPhotometricLight");
static const char *const P_MDLPhotometricLight[] = {"r-o:lightCubeMap", "r-Q:sphericalHarmonicsLevel", "rco:sphericalHarmonicsCoefficients", 0};
static const char *const M_MDLPhotometricLight[] = {"-initWithIESProfile:|o|URL", 0};
cx_class_t MDLScatteringFunction_c __asm__("OBJC_CLASS_$_MDLScatteringFunction"), MDLScatteringFunction_m __asm__("OBJC_METACLASS_$_MDLScatteringFunction");
static const char *const P_MDLScatteringFunction[] = {"wco:name", "r-o:baseColor", "r-o:emission", "r-o:specular", "r-o:materialIndexOfRefraction", "r-o:interfaceIndexOfRefraction", "r-o:normal", "r-o:ambientOcclusion", "r-o:ambientOcclusionScale", 0};
static const char *const M_MDLScatteringFunction[] = {0};
cx_class_t MDLPhysicallyPlausibleScatteringFunction_c __asm__("OBJC_CLASS_$_MDLPhysicallyPlausibleScatteringFunction"), MDLPhysicallyPlausibleScatteringFunction_m __asm__("OBJC_METACLASS_$_MDLPhysicallyPlausibleScatteringFunction");
static const char *const P_MDLPhysicallyPlausibleScatteringFunction[] = {"r-q:version", "r-o:subsurface", "r-o:metallic", "r-o:specularAmount", "r-o:specularTint", "r-o:roughness", "r-o:anisotropic", "r-o:anisotropicRotation", "r-o:sheen", "r-o:sheenTint", "r-o:clearcoat", "r-o:clearcoatGloss", 0};
static const char *const M_MDLPhysicallyPlausibleScatteringFunction[] = {0};
cx_class_t MDLRelativeAssetResolver_c __asm__("OBJC_CLASS_$_MDLRelativeAssetResolver"), MDLRelativeAssetResolver_m __asm__("OBJC_METACLASS_$_MDLRelativeAssetResolver");
static const char *const P_MDLRelativeAssetResolver[] = {"w-o:asset", 0};
static const char *const M_MDLRelativeAssetResolver[] = {"-initWithAsset:|o|asset", 0};
cx_class_t MDLSkeleton_c __asm__("OBJC_CLASS_$_MDLSkeleton"), MDLSkeleton_m __asm__("OBJC_METACLASS_$_MDLSkeleton");
static const char *const P_MDLSkeleton[] = {"r-o:jointPaths", "r-o:jointBindTransforms", "r-o:jointRestTransforms", 0};
static const char *const M_MDLSkeleton[] = {"-initWithName:jointPaths:|oo|name,jointPaths", 0};
cx_class_t MDLSkyCubeTexture_c __asm__("OBJC_CLASS_$_MDLSkyCubeTexture"), MDLSkyCubeTexture_m __asm__("OBJC_METACLASS_$_MDLSkyCubeTexture");
static const char *const P_MDLSkyCubeTexture[] = {"w-f:turbidity", "w-f:sunElevation", "w-f:sunAzimuth", "w-f:upperAtmosphereScattering", "w-f:groundAlbedo", "w-f:horizonElevation", "w-f:gamma", "w-f:exposure", "w-f:brightness", "w-f:contrast", "w-f:saturation", 0};
static const char *const M_MDLSkyCubeTexture[] = {0};
cx_class_t MDLStereoscopicCamera_c __asm__("OBJC_CLASS_$_MDLStereoscopicCamera"), MDLStereoscopicCamera_m __asm__("OBJC_METACLASS_$_MDLStereoscopicCamera");
static const char *const P_MDLStereoscopicCamera[] = {"w-f:interPupillaryDistance", "w-f:leftVergence", "w-f:rightVergence", "w-f:overlap", 0};
static const char *const M_MDLStereoscopicCamera[] = {0};
cx_class_t MDLSubmesh_c __asm__("OBJC_CLASS_$_MDLSubmesh"), MDLSubmesh_m __asm__("OBJC_METACLASS_$_MDLSubmesh");
static const char *const P_MDLSubmesh[] = {"r-o:indexBuffer", "r-Q:indexCount", "r-Q:indexType", "r-q:geometryType", "w-o:material", "w-o:topology", "wco:name", 0};
static const char *const M_MDLSubmesh[] = {"-initWithMDLSubmesh:indexType:geometryType:|oQq|submesh,indexType,geometryType", 0};
cx_class_t MDLSubmeshTopology_c __asm__("OBJC_CLASS_$_MDLSubmeshTopology"), MDLSubmeshTopology_m __asm__("OBJC_METACLASS_$_MDLSubmeshTopology");
static const char *const P_MDLSubmeshTopology[] = {"w-o:faceTopology", "w-Q:faceCount", "w-o:vertexCreaseIndices", "w-o:vertexCreases", "w-Q:vertexCreaseCount", "w-o:edgeCreaseIndices", "w-o:edgeCreases", "w-Q:edgeCreaseCount", "w-o:holes", "w-Q:holeCount", 0};
static const char *const M_MDLSubmeshTopology[] = {"-initWithSubmesh:|o|submesh", 0};
cx_class_t MDLTextureFilter_c __asm__("OBJC_CLASS_$_MDLTextureFilter"), MDLTextureFilter_m __asm__("OBJC_METACLASS_$_MDLTextureFilter");
static const char *const P_MDLTextureFilter[] = {"w-Q:sWrapMode", "w-Q:tWrapMode", "w-Q:rWrapMode", "w-Q:minFilter", "w-Q:magFilter", "w-Q:mipFilter", 0};
static const char *const M_MDLTextureFilter[] = {0};
cx_class_t MDLTextureSampler_c __asm__("OBJC_CLASS_$_MDLTextureSampler"), MDLTextureSampler_m __asm__("OBJC_METACLASS_$_MDLTextureSampler");
static const char *const P_MDLTextureSampler[] = {"w-o:texture", "w-o:hardwareFilter", "w-o:transform", 0};
static const char *const M_MDLTextureSampler[] = {0};
cx_class_t MDLTransform_c __asm__("OBJC_CLASS_$_MDLTransform"), MDLTransform_m __asm__("OBJC_METACLASS_$_MDLTransform");
static const char *const P_MDLTransform[] = {"w-f:translation", "w-f:rotation", "w-f:shear", "w-f:scale", 0};
static const char *const M_MDLTransform[] = {"-initWithIdentity||", "-initWithTransformComponent:|o|component", "-initWithTransformComponent:resetsTransform:|oB|component,resetsTransform", 0};
cx_class_t MDLTransformMatrixOp_c __asm__("OBJC_CLASS_$_MDLTransformMatrixOp"), MDLTransformMatrixOp_m __asm__("OBJC_METACLASS_$_MDLTransformMatrixOp");
static const char *const P_MDLTransformMatrixOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformMatrixOp[] = {0};
cx_class_t MDLTransformOrientOp_c __asm__("OBJC_CLASS_$_MDLTransformOrientOp"), MDLTransformOrientOp_m __asm__("OBJC_METACLASS_$_MDLTransformOrientOp");
static const char *const P_MDLTransformOrientOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformOrientOp[] = {0};
cx_class_t MDLTransformRotateOp_c __asm__("OBJC_CLASS_$_MDLTransformRotateOp"), MDLTransformRotateOp_m __asm__("OBJC_METACLASS_$_MDLTransformRotateOp");
static const char *const P_MDLTransformRotateOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformRotateOp[] = {0};
cx_class_t MDLTransformRotateXOp_c __asm__("OBJC_CLASS_$_MDLTransformRotateXOp"), MDLTransformRotateXOp_m __asm__("OBJC_METACLASS_$_MDLTransformRotateXOp");
static const char *const P_MDLTransformRotateXOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformRotateXOp[] = {0};
cx_class_t MDLTransformRotateYOp_c __asm__("OBJC_CLASS_$_MDLTransformRotateYOp"), MDLTransformRotateYOp_m __asm__("OBJC_METACLASS_$_MDLTransformRotateYOp");
static const char *const P_MDLTransformRotateYOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformRotateYOp[] = {0};
cx_class_t MDLTransformRotateZOp_c __asm__("OBJC_CLASS_$_MDLTransformRotateZOp"), MDLTransformRotateZOp_m __asm__("OBJC_METACLASS_$_MDLTransformRotateZOp");
static const char *const P_MDLTransformRotateZOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformRotateZOp[] = {0};
cx_class_t MDLTransformScaleOp_c __asm__("OBJC_CLASS_$_MDLTransformScaleOp"), MDLTransformScaleOp_m __asm__("OBJC_METACLASS_$_MDLTransformScaleOp");
static const char *const P_MDLTransformScaleOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformScaleOp[] = {0};
cx_class_t MDLTransformStack_c __asm__("OBJC_CLASS_$_MDLTransformStack"), MDLTransformStack_m __asm__("OBJC_METACLASS_$_MDLTransformStack");
static const char *const P_MDLTransformStack[] = {"rco:keyTimes", "rco:transformOps", 0};
static const char *const M_MDLTransformStack[] = {0};
cx_class_t MDLTransformTranslateOp_c __asm__("OBJC_CLASS_$_MDLTransformTranslateOp"), MDLTransformTranslateOp_m __asm__("OBJC_METACLASS_$_MDLTransformTranslateOp");
static const char *const P_MDLTransformTranslateOp[] = {"r-o:name", "r-o:animatedValue", 0};
static const char *const M_MDLTransformTranslateOp[] = {0};
cx_class_t MDLURLTexture_c __asm__("OBJC_CLASS_$_MDLURLTexture"), MDLURLTexture_m __asm__("OBJC_METACLASS_$_MDLURLTexture");
static const char *const P_MDLURLTexture[] = {"wco:URL", 0};
static const char *const M_MDLURLTexture[] = {"-initWithURL:name:|oo|URL,name", 0};
cx_class_t MDLUtility_c __asm__("OBJC_CLASS_$_MDLUtility"), MDLUtility_m __asm__("OBJC_METACLASS_$_MDLUtility");
static const char *const P_MDLUtility[] = {0};
static const char *const M_MDLUtility[] = {0};
cx_class_t MDLVertexAttribute_c __asm__("OBJC_CLASS_$_MDLVertexAttribute"), MDLVertexAttribute_m __asm__("OBJC_METACLASS_$_MDLVertexAttribute");
static const char *const P_MDLVertexAttribute[] = {"wco:name", "w-Q:format", "w-Q:offset", "w-Q:bufferIndex", "w-d:time", 0};
static const char *const M_MDLVertexAttribute[] = {"-initWithName:format:offset:bufferIndex:|oQQQ|name,format,offset,bufferIndex", 0};
cx_class_t MDLVertexAttributeData_c __asm__("OBJC_CLASS_$_MDLVertexAttributeData"), MDLVertexAttributeData_m __asm__("OBJC_METACLASS_$_MDLVertexAttributeData");
static const char *const P_MDLVertexAttributeData[] = {"w-o:map", "w-Q:stride", "w-Q:format", "w-Q:bufferSize", 0};
static const char *const M_MDLVertexAttributeData[] = {0};
cx_class_t MDLVertexBufferLayout_c __asm__("OBJC_CLASS_$_MDLVertexBufferLayout"), MDLVertexBufferLayout_m __asm__("OBJC_METACLASS_$_MDLVertexBufferLayout");
static const char *const P_MDLVertexBufferLayout[] = {"w-Q:stride", 0};
static const char *const M_MDLVertexBufferLayout[] = {"-initWithStride:|Q|stride", 0};
cx_class_t MDLVertexDescriptor_c __asm__("OBJC_CLASS_$_MDLVertexDescriptor"), MDLVertexDescriptor_m __asm__("OBJC_METACLASS_$_MDLVertexDescriptor");
static const char *const P_MDLVertexDescriptor[] = {"w-o:attributes", "w-o:layouts", 0};
static const char *const M_MDLVertexDescriptor[] = {"-initWithVertexDescriptor:|o|vertexDescriptor", 0};
cx_class_t MDLVoxelArray_c __asm__("OBJC_CLASS_$_MDLVoxelArray"), MDLVoxelArray_m __asm__("OBJC_METACLASS_$_MDLVoxelArray");
static const char *const P_MDLVoxelArray[] = {"r-Q:count", "r-B:isValidSignedShellField", "w-f:shellFieldInteriorThickness", "w-f:shellFieldExteriorThickness", 0};
static const char *const M_MDLVoxelArray[] = {"-initWithAsset:divisions:patchRadius:|oif|asset,divisions,patchRadius", "-initWithAsset:divisions:interiorShells:exteriorShells:patchRadius:|oiiif|asset,divisions,interiorShells,exteriorShells,patchRadius", "-initWithAsset:divisions:interiorNBWidth:exteriorNBWidth:patchRadius:|oifff|asset,divisions,interiorNBWidth,exteriorNBWidth,patchRadius", 0};

/* ---------------------------------------------------------------- NaturalLanguage */
cx_class_t NLContextualEmbedding_c __asm__("OBJC_CLASS_$_NLContextualEmbedding"), NLContextualEmbedding_m __asm__("OBJC_METACLASS_$_NLContextualEmbedding");
static const char *const P_NLContextualEmbedding[] = {"rco:modelIdentifier", "rco:languages", "rco:scripts", "r-Q:revision", "r-Q:dimension", "r-Q:maximumSequenceLength", "r-B:hasAvailableAssets", 0};
static const char *const M_NLContextualEmbedding[] = {"+contextualEmbeddingWithModelIdentifier:|o|modelIdentifier", "+contextualEmbeddingWithLanguage:|o|language", "+contextualEmbeddingWithScript:|o|script", 0};
cx_class_t NLContextualEmbeddingResult_c __asm__("OBJC_CLASS_$_NLContextualEmbeddingResult"), NLContextualEmbeddingResult_m __asm__("OBJC_METACLASS_$_NLContextualEmbeddingResult");
static const char *const P_NLContextualEmbeddingResult[] = {"rco:string", "rco:language", "r-Q:sequenceLength", 0};
static const char *const M_NLContextualEmbeddingResult[] = {0};
cx_class_t NLGazetteer_c __asm__("OBJC_CLASS_$_NLGazetteer"), NLGazetteer_m __asm__("OBJC_METACLASS_$_NLGazetteer");
static const char *const P_NLGazetteer[] = {"rco:language", "rco:data", 0};
static const char *const M_NLGazetteer[] = {0};
cx_class_t NLModel_c __asm__("OBJC_CLASS_$_NLModel"), NLModel_m __asm__("OBJC_METACLASS_$_NLModel");
static const char *const P_NLModel[] = {"rco:configuration", 0};
static const char *const M_NLModel[] = {0};
cx_class_t NLModelConfiguration_c __asm__("OBJC_CLASS_$_NLModelConfiguration"), NLModelConfiguration_m __asm__("OBJC_METACLASS_$_NLModelConfiguration");
static const char *const P_NLModelConfiguration[] = {"r-q:type", "rco:language", "r-Q:revision", 0};
static const char *const M_NLModelConfiguration[] = {0};

/* ---------------------------------------------------------------- NearbyInteraction */
cx_class_t NIAlgorithmConvergence_c __asm__("OBJC_CLASS_$_NIAlgorithmConvergence"), NIAlgorithmConvergence_m __asm__("OBJC_METACLASS_$_NIAlgorithmConvergence");
static const char *const P_NIAlgorithmConvergence[] = {"r-q:status", "r-o:reasons", 0};
static const char *const M_NIAlgorithmConvergence[] = {0};
cx_class_t NIConfiguration_c __asm__("OBJC_CLASS_$_NIConfiguration"), NIConfiguration_m __asm__("OBJC_METACLASS_$_NIConfiguration");
static const char *const P_NIConfiguration[] = {0};
static const char *const M_NIConfiguration[] = {0};
cx_class_t NIDLTDOAConfiguration_c __asm__("OBJC_CLASS_$_NIDLTDOAConfiguration"), NIDLTDOAConfiguration_m __asm__("OBJC_METACLASS_$_NIDLTDOAConfiguration");
static const char *const P_NIDLTDOAConfiguration[] = {"w-q:networkIdentifier", "w-q:discoveryMethod", 0};
static const char *const M_NIDLTDOAConfiguration[] = {"-initWithNetworkIdentifier:|q|networkIdentifier", "-initWithNetworkIdentifier:discoveryMethod:|qq|networkIdentifier,discoveryMethod", 0};
cx_class_t NIDLTDOAMeasurement_c __asm__("OBJC_CLASS_$_NIDLTDOAMeasurement"), NIDLTDOAMeasurement_m __asm__("OBJC_METACLASS_$_NIDLTDOAMeasurement");
static const char *const P_NIDLTDOAMeasurement[] = {"r-Q:address", "r-Q:clusterInitiatorAddress", "r-q:measurementType", "r-d:transmitTime", "r-Q:rawTransmitTime", "r-d:receiveTime", "r-Q:rawReceiveTime", "r-d:signalStrength", "r-d:carrierFrequencyOffset", "r-o:responderClockFrequencyOffset", "r-q:coordinatesType", "rco:floorElevation", 0};
static const char *const M_NIDLTDOAMeasurement[] = {0};
cx_class_t NIDLTDOAMeasurementFloorElevation_c __asm__("OBJC_CLASS_$_NIDLTDOAMeasurementFloorElevation"), NIDLTDOAMeasurementFloorElevation_m __asm__("OBJC_METACLASS_$_NIDLTDOAMeasurementFloorElevation");
static const char *const P_NIDLTDOAMeasurementFloorElevation[] = {"r-q:floorNumber", "r-d:height", 0};
static const char *const M_NIDLTDOAMeasurementFloorElevation[] = {0};
cx_class_t NIDiscoveryToken_c __asm__("OBJC_CLASS_$_NIDiscoveryToken"), NIDiscoveryToken_m __asm__("OBJC_METACLASS_$_NIDiscoveryToken");
static const char *const P_NIDiscoveryToken[] = {"rco:deviceCapabilities", 0};
static const char *const M_NIDiscoveryToken[] = {0};
cx_class_t NINearbyAccessoryConfiguration_c __asm__("OBJC_CLASS_$_NINearbyAccessoryConfiguration"), NINearbyAccessoryConfiguration_m __asm__("OBJC_METACLASS_$_NINearbyAccessoryConfiguration");
static const char *const P_NINearbyAccessoryConfiguration[] = {"rco:accessoryDiscoveryToken", "w-B:cameraAssistanceEnabled:isCameraAssistanceEnabled", 0};
static const char *const M_NINearbyAccessoryConfiguration[] = {"-initWithBluetoothChannelSoundingIdentifier:previousBluetoothIdentifier:|oo|bluetoothIdentifier,previousBluetoothIdentifier", 0};
cx_class_t NINearbyObject_c __asm__("OBJC_CLASS_$_NINearbyObject"), NINearbyObject_m __asm__("OBJC_METACLASS_$_NINearbyObject");
static const char *const P_NINearbyObject[] = {"rco:discoveryToken", "r-f:distance", "r-q:verticalDirectionEstimate", "r-f:horizontalAngle", 0};
static const char *const M_NINearbyObject[] = {0};
cx_class_t NINearbyPeerConfiguration_c __asm__("OBJC_CLASS_$_NINearbyPeerConfiguration"), NINearbyPeerConfiguration_m __asm__("OBJC_METACLASS_$_NINearbyPeerConfiguration");
static const char *const P_NINearbyPeerConfiguration[] = {"rco:peerDiscoveryToken", "w-B:cameraAssistanceEnabled:isCameraAssistanceEnabled", "w-B:extendedDistanceMeasurementEnabled:isExtendedDistanceMeasurementEnabled", 0};
static const char *const M_NINearbyPeerConfiguration[] = {"-initWithPeerToken:|o|peerToken", 0};
cx_class_t NISession_c __asm__("OBJC_CLASS_$_NISession"), NISession_m __asm__("OBJC_METACLASS_$_NISession");
static const char *const P_NISession[] = {"w-o:delegate", "rco:discoveryToken", "rco:configuration", "w-o:originBody", 0};
static const char *const M_NISession[] = {0};

/* ---------------------------------------------------------------- OSLog */
cx_class_t OSLogEntryActivity_c __asm__("OBJC_CLASS_$_OSLogEntryActivity"), OSLogEntryActivity_m __asm__("OBJC_METACLASS_$_OSLogEntryActivity");
static const char *const P_OSLogEntryActivity[] = {0};
static const char *const M_OSLogEntryActivity[] = {0};
cx_class_t OSLogEntryBoundary_c __asm__("OBJC_CLASS_$_OSLogEntryBoundary"), OSLogEntryBoundary_m __asm__("OBJC_METACLASS_$_OSLogEntryBoundary");
static const char *const P_OSLogEntryBoundary[] = {0};
static const char *const M_OSLogEntryBoundary[] = {0};
cx_class_t OSLogEntrySignpost_c __asm__("OBJC_CLASS_$_OSLogEntrySignpost"), OSLogEntrySignpost_m __asm__("OBJC_METACLASS_$_OSLogEntrySignpost");
static const char *const P_OSLogEntrySignpost[] = {"r-o:signpostName", "r-q:signpostType", 0};
static const char *const M_OSLogEntrySignpost[] = {0};
cx_class_t OSLogEnumerator_c __asm__("OBJC_CLASS_$_OSLogEnumerator"), OSLogEnumerator_m __asm__("OBJC_METACLASS_$_OSLogEnumerator");
static const char *const P_OSLogEnumerator[] = {0};
static const char *const M_OSLogEnumerator[] = {0};
cx_class_t OSLogMessageComponent_c __asm__("OBJC_CLASS_$_OSLogMessageComponent"), OSLogMessageComponent_m __asm__("OBJC_METACLASS_$_OSLogMessageComponent");
static const char *const P_OSLogMessageComponent[] = {"r-o:formatSubstring", "r-o:placeholder", "r-q:argumentCategory", "r-o:argumentDataValue", "r-d:argumentDoubleValue", "r-q:argumentInt64Value", "r-o:argumentNumberValue", "r-o:argumentStringValue", "r-Q:argumentUInt64Value", 0};
static const char *const M_OSLogMessageComponent[] = {0};
cx_class_t OSLogPosition_c __asm__("OBJC_CLASS_$_OSLogPosition"), OSLogPosition_m __asm__("OBJC_METACLASS_$_OSLogPosition");
static const char *const P_OSLogPosition[] = {0};
static const char *const M_OSLogPosition[] = {0};

/* ---------------------------------------------------------------- PencilKit */
cx_class_t PKConvertedBezierPoint_c __asm__("OBJC_CLASS_$_PKConvertedBezierPoint"), PKConvertedBezierPoint_m __asm__("OBJC_METACLASS_$_PKConvertedBezierPoint");
static const char *const P_PKConvertedBezierPoint[] = {"r-q:index", "r-q:pointCount", "r-P:location", "r-q:bezierSegmentIndex", 0};
static const char *const M_PKConvertedBezierPoint[] = {0};
cx_class_t PKDrawing_c __asm__("OBJC_CLASS_$_PKDrawing"), PKDrawing_m __asm__("OBJC_METACLASS_$_PKDrawing");
static const char *const P_PKDrawing[] = {"r-o:strokes", "r-4:bounds", "r-q:requiredContentVersion", 0};
static const char *const M_PKDrawing[] = {"-initWithStrokes:|o|strokes", 0};
cx_class_t PKTool_c __asm__("OBJC_CLASS_$_PKTool"), PKTool_m __asm__("OBJC_METACLASS_$_PKTool");
static const char *const P_PKTool[] = {0};
static const char *const M_PKTool[] = {0};
cx_class_t PKEraserTool_c __asm__("OBJC_CLASS_$_PKEraserTool"), PKEraserTool_m __asm__("OBJC_METACLASS_$_PKEraserTool");
static const char *const P_PKEraserTool[] = {"r-q:eraserType", "r-d:width", 0};
static const char *const M_PKEraserTool[] = {"-initWithEraserType:|q|eraserType", "-initWithEraserType:width:|qd|eraserType,width", 0};
cx_class_t PKFloatRange_c __asm__("OBJC_CLASS_$_PKFloatRange"), PKFloatRange_m __asm__("OBJC_METACLASS_$_PKFloatRange");
static const char *const P_PKFloatRange[] = {"r-d:lowerBound", "r-d:upperBound", 0};
static const char *const M_PKFloatRange[] = {"-initWithLowerBound:upperBound:|dd|lowerBound,upperBound", 0};
cx_class_t PKInk_c __asm__("OBJC_CLASS_$_PKInk"), PKInk_m __asm__("OBJC_METACLASS_$_PKInk");
static const char *const P_PKInk[] = {"r-o:inkType", "r-o:color", "r-q:requiredContentVersion", 0};
static const char *const M_PKInk[] = {"-initWithInkType:color:|oo|type,color", 0};
cx_class_t PKInkingTool_c __asm__("OBJC_CLASS_$_PKInkingTool"), PKInkingTool_m __asm__("OBJC_METACLASS_$_PKInkingTool");
static const char *const P_PKInkingTool[] = {"r-o:inkType", "r-o:color", "r-d:width", "r-d:azimuth", "r-o:ink", "r-q:requiredContentVersion", 0};
static const char *const M_PKInkingTool[] = {"-initWithInkType:color:width:|ood|type,color,width", "-initWithInkType:color:width:azimuth:|oodd|type,color,width,angle", "-initWithInkType:color:|oo|type,color", "-initWithInk:width:|od|ink,width", 0};
cx_class_t PKLassoTool_c __asm__("OBJC_CLASS_$_PKLassoTool"), PKLassoTool_m __asm__("OBJC_METACLASS_$_PKLassoTool");
static const char *const P_PKLassoTool[] = {0};
static const char *const M_PKLassoTool[] = {0};
cx_class_t PKStroke_c __asm__("OBJC_CLASS_$_PKStroke"), PKStroke_m __asm__("OBJC_METACLASS_$_PKStroke");
static const char *const P_PKStroke[] = {"r-q:requiredContentVersion", "r-o:ink", "r-o:strokeID", "r-o:path", "r-o:mask", "r-4:renderBounds", "r-o:maskedPathRanges", "r-I:randomSeed", "r-o:renderGroupID", "r-o:renderState", 0};
static const char *const M_PKStroke[] = {0};
cx_class_t PKStrokePath_c __asm__("OBJC_CLASS_$_PKStrokePath"), PKStrokePath_m __asm__("OBJC_METACLASS_$_PKStrokePath");
static const char *const P_PKStrokePath[] = {"r-o:strokePathID", "r-Q:count", "r-o:creationDate", 0};
static const char *const M_PKStrokePath[] = {"-initWithControlPoints:creationDate:|oo|controlPoints,creationDate", "-initWithControlPoints:creationDate:strokePathID:|ooo|controlPoints,creationDate,strokePathID", 0};
cx_class_t PKStrokePoint_c __asm__("OBJC_CLASS_$_PKStrokePoint"), PKStrokePoint_m __asm__("OBJC_METACLASS_$_PKStrokePoint");
static const char *const P_PKStrokePoint[] = {"r-P:location", "r-d:timeOffset", "r-P:size", "r-d:opacity", "r-d:force", "r-d:azimuth", "r-d:altitude", "r-d:secondaryScale", "r-d:threshold", "r-d:lateralJitter", 0};
static const char *const M_PKStrokePoint[] = {0};
cx_class_t PKStrokeRenderState_c __asm__("OBJC_CLASS_$_PKStrokeRenderState"), PKStrokeRenderState_m __asm__("OBJC_METACLASS_$_PKStrokeRenderState");
static const char *const P_PKStrokeRenderState[] = {"w-P:grainOffset", 0};
static const char *const M_PKStrokeRenderState[] = {0};
cx_class_t PKToolPickerItem_c __asm__("OBJC_CLASS_$_PKToolPickerItem"), PKToolPickerItem_m __asm__("OBJC_METACLASS_$_PKToolPickerItem");
static const char *const P_PKToolPickerItem[] = {"r-o:identifier", "r-o:tool", 0};
static const char *const M_PKToolPickerItem[] = {0};
cx_class_t PKToolPickerEraserItem_c __asm__("OBJC_CLASS_$_PKToolPickerEraserItem"), PKToolPickerEraserItem_m __asm__("OBJC_METACLASS_$_PKToolPickerEraserItem");
static const char *const P_PKToolPickerEraserItem[] = {"r-o:eraserTool", 0};
static const char *const M_PKToolPickerEraserItem[] = {"-initWithEraserType:|q|eraserType", "-initWithEraserType:width:|qd|eraserType,width", 0};
cx_class_t PKToolPickerInkingItem_c __asm__("OBJC_CLASS_$_PKToolPickerInkingItem"), PKToolPickerInkingItem_m __asm__("OBJC_METACLASS_$_PKToolPickerInkingItem");
static const char *const P_PKToolPickerInkingItem[] = {"r-o:inkingTool", "w-B:allowsColorSelection", 0};
static const char *const M_PKToolPickerInkingItem[] = {"-initWithInkType:|o|inkType", "-initWithInkType:color:|oo|inkType,color", "-initWithInkType:width:|od|inkType,width", "-initWithInkType:color:width:|ood|inkType,color,width", "-initWithInkType:color:width:identifier:|oodo|inkType,color,width,identifier", "-initWithInkType:color:width:azimuth:identifier:|ooddo|inkType,color,width,azimuth,identifier", 0};

/* ---------------------------------------------------------------- Photos */
cx_class_t PHAssetExtendedMetadata_c __asm__("OBJC_CLASS_$_PHAssetExtendedMetadata"), PHAssetExtendedMetadata_m __asm__("OBJC_METACLASS_$_PHAssetExtendedMetadata");
static const char *const P_PHAssetExtendedMetadata[] = {"rco:caption", "rco:originalFilename", "rco:keywords", 0};
static const char *const M_PHAssetExtendedMetadata[] = {0};
cx_class_t PHObject_c __asm__("OBJC_CLASS_$_PHObject"), PHObject_m __asm__("OBJC_METACLASS_$_PHObject");
static const char *const P_PHObject[] = {"rco:localIdentifier", 0};
static const char *const M_PHObject[] = {0};
cx_class_t PHAssetResourceUploadJob_c __asm__("OBJC_CLASS_$_PHAssetResourceUploadJob"), PHAssetResourceUploadJob_m __asm__("OBJC_METACLASS_$_PHAssetResourceUploadJob");
static const char *const P_PHAssetResourceUploadJob[] = {"r-o:resource", "r-o:destination", "rco:responseHeaderFields", "r-q:state", "r-q:type", "r-o:error", 0};
static const char *const M_PHAssetResourceUploadJob[] = {0};
cx_class_t PHChangeRequest_c __asm__("OBJC_CLASS_$_PHChangeRequest"), PHChangeRequest_m __asm__("OBJC_METACLASS_$_PHChangeRequest");
static const char *const P_PHChangeRequest[] = {0};
static const char *const M_PHChangeRequest[] = {0};
cx_class_t PHAssetResourceUploadJobChangeRequest_c __asm__("OBJC_CLASS_$_PHAssetResourceUploadJobChangeRequest"), PHAssetResourceUploadJobChangeRequest_m __asm__("OBJC_METACLASS_$_PHAssetResourceUploadJobChangeRequest");
static const char *const P_PHAssetResourceUploadJobChangeRequest[] = {"r-o:placeholderForCreatedAssetResourceUploadJob", 0};
static const char *const M_PHAssetResourceUploadJobChangeRequest[] = {"+creationRequestForJobWithDestination:resource:|oo|destination,resource", "+creationRequestForDownloadJobWithResource:|o|resource", "+changeRequestForUploadJob:|o|job", 0};
cx_class_t PHAssetResourceUploadJobOptions_c __asm__("OBJC_CLASS_$_PHAssetResourceUploadJobOptions"), PHAssetResourceUploadJobOptions_m __asm__("OBJC_METACLASS_$_PHAssetResourceUploadJobOptions");
static const char *const P_PHAssetResourceUploadJobOptions[] = {"w-B:preventsExpensiveNetworkAccess", 0};
static const char *const M_PHAssetResourceUploadJobOptions[] = {0};
cx_class_t PHCloudIdentifier_c __asm__("OBJC_CLASS_$_PHCloudIdentifier"), PHCloudIdentifier_m __asm__("OBJC_METACLASS_$_PHCloudIdentifier");
static const char *const P_PHCloudIdentifier[] = {"r-o:archivalStringValue", "r-o:stringValue", 0};
static const char *const M_PHCloudIdentifier[] = {"-initWithArchivalStringValue:|o|archivalString", "-initWithStringValue:|o|stringValue", 0};
cx_class_t PHCloudIdentifierMapping_c __asm__("OBJC_CLASS_$_PHCloudIdentifierMapping"), PHCloudIdentifierMapping_m __asm__("OBJC_METACLASS_$_PHCloudIdentifierMapping");
static const char *const P_PHCloudIdentifierMapping[] = {"r-o:cloudIdentifier", "r-o:error", 0};
static const char *const M_PHCloudIdentifierMapping[] = {0};
cx_class_t PHCollection_c __asm__("OBJC_CLASS_$_PHCollection"), PHCollection_m __asm__("OBJC_METACLASS_$_PHCollection");
static const char *const P_PHCollection[] = {"r-B:canContainAssets", "r-B:canContainCollections", "r-o:localizedTitle", "r-o:modificationDate", 0};
static const char *const M_PHCollection[] = {0};
cx_class_t PHCollectionListChangeRequest_c __asm__("OBJC_CLASS_$_PHCollectionListChangeRequest"), PHCollectionListChangeRequest_m __asm__("OBJC_METACLASS_$_PHCollectionListChangeRequest");
static const char *const P_PHCollectionListChangeRequest[] = {"r-o:placeholderForCreatedCollectionList", "w-o:title", 0};
static const char *const M_PHCollectionListChangeRequest[] = {"+creationRequestForCollectionListWithTitle:|o|title", "+changeRequestForCollectionList:|o|collectionList", "+changeRequestForCollectionList:childCollections:|oo|collectionList,childCollections", "+changeRequestForTopLevelCollectionListUserCollections:|o|childCollections", 0};
cx_class_t PHContentEditingInput_c __asm__("OBJC_CLASS_$_PHContentEditingInput"), PHContentEditingInput_m __asm__("OBJC_METACLASS_$_PHContentEditingInput");
static const char *const P_PHContentEditingInput[] = {"r-q:mediaType", "r-Q:mediaSubtypes", "rco:creationDate", "rco:location", "rco:contentType", "rco:uniformTypeIdentifier", "r-q:playbackStyle", "r-o:adjustmentData", "r-o:displaySizeImage", "rco:fullSizeImageURL", "r-i:fullSizeImageOrientation", "r-o:avAsset", "r-o:audiovisualAsset", "r-o:livePhoto", 0};
static const char *const M_PHContentEditingInput[] = {0};
cx_class_t PHLivePhotoEditingContext_c __asm__("OBJC_CLASS_$_PHLivePhotoEditingContext"), PHLivePhotoEditingContext_m __asm__("OBJC_METACLASS_$_PHLivePhotoEditingContext");
static const char *const P_PHLivePhotoEditingContext[] = {"r-o:fullSizeImage", "w-k:frameProcessor", "w-f:audioVolume", 0};
static const char *const M_PHLivePhotoEditingContext[] = {"-initWithLivePhotoEditingInput:|o|livePhotoInput", 0};
cx_class_t PHLocalIdentifierMapping_c __asm__("OBJC_CLASS_$_PHLocalIdentifierMapping"), PHLocalIdentifierMapping_m __asm__("OBJC_METACLASS_$_PHLocalIdentifierMapping");
static const char *const P_PHLocalIdentifierMapping[] = {"r-o:localIdentifier", "r-o:error", 0};
static const char *const M_PHLocalIdentifierMapping[] = {0};
cx_class_t PHPersistentChange_c __asm__("OBJC_CLASS_$_PHPersistentChange"), PHPersistentChange_m __asm__("OBJC_METACLASS_$_PHPersistentChange");
static const char *const P_PHPersistentChange[] = {"r-o:changeToken", 0};
static const char *const M_PHPersistentChange[] = {0};
cx_class_t PHPersistentChangeFetchResult_c __asm__("OBJC_CLASS_$_PHPersistentChangeFetchResult"), PHPersistentChangeFetchResult_m __asm__("OBJC_METACLASS_$_PHPersistentChangeFetchResult");
static const char *const P_PHPersistentChangeFetchResult[] = {0};
static const char *const M_PHPersistentChangeFetchResult[] = {0};
cx_class_t PHPersistentChangeToken_c __asm__("OBJC_CLASS_$_PHPersistentChangeToken"), PHPersistentChangeToken_m __asm__("OBJC_METACLASS_$_PHPersistentChangeToken");
static const char *const P_PHPersistentChangeToken[] = {0};
static const char *const M_PHPersistentChangeToken[] = {0};
cx_class_t PHPersistentObjectChangeDetails_c __asm__("OBJC_CLASS_$_PHPersistentObjectChangeDetails"), PHPersistentObjectChangeDetails_m __asm__("OBJC_METACLASS_$_PHPersistentObjectChangeDetails");
static const char *const P_PHPersistentObjectChangeDetails[] = {"r-q:objectType", "r-o:insertedLocalIdentifiers", "r-o:updatedLocalIdentifiers", "r-o:deletedLocalIdentifiers", 0};
static const char *const M_PHPersistentObjectChangeDetails[] = {0};
cx_class_t PHProject_c __asm__("OBJC_CLASS_$_PHProject"), PHProject_m __asm__("OBJC_METACLASS_$_PHProject");
static const char *const P_PHProject[] = {"r-o:projectExtensionData", "r-B:hasProjectPreview", 0};
static const char *const M_PHProject[] = {0};
cx_class_t PHProjectChangeRequest_c __asm__("OBJC_CLASS_$_PHProjectChangeRequest"), PHProjectChangeRequest_m __asm__("OBJC_METACLASS_$_PHProjectChangeRequest");
static const char *const P_PHProjectChangeRequest[] = {"wco:title", "wco:projectExtensionData", 0};
static const char *const M_PHProjectChangeRequest[] = {"-initWithProject:|o|project", 0};

/* ---------------------------------------------------------------- PreferencePanes */
cx_class_t NSPreferencePane_c __asm__("OBJC_CLASS_$_NSPreferencePane"), NSPreferencePane_m __asm__("OBJC_METACLASS_$_NSPreferencePane");
static const char *const P_NSPreferencePane[] = {"r-o:bundle", "r-o:mainNibName", "r-Q:shouldUnselect", "w-o:mainView", "w-o:initialKeyView", "w-o:firstKeyView", "w-o:lastKeyView", "r-B:autoSaveTextFields", "r-B:selected:isSelected", 0};
static const char *const M_NSPreferencePane[] = {"-initWithBundle:|o|bundle", 0};

/* ---------------------------------------------------------------- PushKit */
cx_class_t PKPushCredentials_c __asm__("OBJC_CLASS_$_PKPushCredentials"), PKPushCredentials_m __asm__("OBJC_METACLASS_$_PKPushCredentials");
static const char *const P_PKPushCredentials[] = {"rco:type", "rco:token", 0};
static const char *const M_PKPushCredentials[] = {0};
cx_class_t PKPushPayload_c __asm__("OBJC_CLASS_$_PKPushPayload"), PKPushPayload_m __asm__("OBJC_METACLASS_$_PKPushPayload");
static const char *const P_PKPushPayload[] = {"rco:type", "rco:dictionaryPayload", 0};
static const char *const M_PKPushPayload[] = {0};
cx_class_t PKVoIPPushMetadata_c __asm__("OBJC_CLASS_$_PKVoIPPushMetadata"), PKVoIPPushMetadata_m __asm__("OBJC_METACLASS_$_PKVoIPPushMetadata");
static const char *const P_PKVoIPPushMetadata[] = {"r-B:mustReport", 0};
static const char *const M_PKVoIPPushMetadata[] = {0};

/* ---------------------------------------------------------------- QuartzFilters */
cx_class_t QuartzFilter_c __asm__("OBJC_CLASS_$_QuartzFilter"), QuartzFilter_m __asm__("OBJC_METACLASS_$_QuartzFilter");
static const char *const P_QuartzFilter[] = {0};
static const char *const M_QuartzFilter[] = {"+quartzFilterWithURL:|o|aURL", "+quartzFilterWithProperties:|o|properties", "+quartzFilterWithOutputIntents:|o|outputIntents", 0};
cx_class_t QuartzFilterManager_c __asm__("OBJC_CLASS_$_QuartzFilterManager"), QuartzFilterManager_m __asm__("OBJC_METACLASS_$_QuartzFilterManager");
static const char *const P_QuartzFilterManager[] = {0};
static const char *const M_QuartzFilterManager[] = {"+filterManager||", 0};
cx_class_t QuartzFilterView_c __asm__("OBJC_CLASS_$_QuartzFilterView"), QuartzFilterView_m __asm__("OBJC_METACLASS_$_QuartzFilterView");
static const char *const P_QuartzFilterView[] = {0};
static const char *const M_QuartzFilterView[] = {0};

/* ---------------------------------------------------------------- SceneKit */
cx_class_t SCNConstraint_c __asm__("OBJC_CLASS_$_SCNConstraint"), SCNConstraint_m __asm__("OBJC_METACLASS_$_SCNConstraint");
static const char *const P_SCNConstraint[] = {"w-B:enabled", "w-d:influenceFactor", "w-B:incremental:isIncremental", 0};
static const char *const M_SCNConstraint[] = {0};
cx_class_t SCNAccelerationConstraint_c __asm__("OBJC_CLASS_$_SCNAccelerationConstraint"), SCNAccelerationConstraint_m __asm__("OBJC_METACLASS_$_SCNAccelerationConstraint");
static const char *const P_SCNAccelerationConstraint[] = {"w-d:maximumLinearAcceleration", "w-d:maximumLinearVelocity", "w-d:decelerationDistance", "w-d:damping", 0};
static const char *const M_SCNAccelerationConstraint[] = {"+accelerationConstraint||", 0};
cx_class_t SCNAnimation_c __asm__("OBJC_CLASS_$_SCNAnimation"), SCNAnimation_m __asm__("OBJC_METACLASS_$_SCNAnimation");
static const char *const P_SCNAnimation[] = {"w-d:duration", "wco:keyPath", "w-o:timingFunction", "w-d:blendInDuration", "w-d:blendOutDuration", "w-B:removedOnCompletion:isRemovedOnCompletion", "w-B:appliedOnCompletion:isAppliedOnCompletion", "w-d:repeatCount", "w-B:autoreverses", "w-d:startDelay", "w-d:timeOffset", "w-B:fillsForward", "w-B:fillsBackward", "w-B:usesSceneTimeBase", "w-k:animationDidStart", "w-k:animationDidStop", "wco:animationEvents", "w-B:additive:isAdditive", "w-B:cumulative:isCumulative", 0};
static const char *const M_SCNAnimation[] = {"+animationWithContentsOfURL:|o|animationUrl", "+animationNamed:|o|animationName", "+animationWithCAAnimation:|o|caAnimation", 0};
cx_class_t SCNAnimationEvent_c __asm__("OBJC_CLASS_$_SCNAnimationEvent"), SCNAnimationEvent_m __asm__("OBJC_METACLASS_$_SCNAnimationEvent");
static const char *const P_SCNAnimationEvent[] = {0};
static const char *const M_SCNAnimationEvent[] = {"+animationEventWithKeyTime:block:|dk|time,eventBlock", 0};
cx_class_t SCNAnimationPlayer_c __asm__("OBJC_CLASS_$_SCNAnimationPlayer"), SCNAnimationPlayer_m __asm__("OBJC_METACLASS_$_SCNAnimationPlayer");
static const char *const P_SCNAnimationPlayer[] = {"r-o:animation", "w-d:speed", "w-d:blendFactor", "w-B:paused", 0};
static const char *const M_SCNAnimationPlayer[] = {"+animationPlayerWithAnimation:|o|animation", 0};
cx_class_t SCNAudioPlayer_c __asm__("OBJC_CLASS_$_SCNAudioPlayer"), SCNAudioPlayer_m __asm__("OBJC_METACLASS_$_SCNAudioPlayer");
static const char *const P_SCNAudioPlayer[] = {"w-k:willStartPlayback", "w-k:didFinishPlayback", "r-o:audioNode", "r-o:audioSource", 0};
static const char *const M_SCNAudioPlayer[] = {"-initWithSource:|o|source", "-initWithAVAudioNode:|o|audioNode", "+audioPlayerWithSource:|o|source", "+audioPlayerWithAVAudioNode:|o|audioNode", 0};
cx_class_t SCNAudioSource_c __asm__("OBJC_CLASS_$_SCNAudioSource"), SCNAudioSource_m __asm__("OBJC_METACLASS_$_SCNAudioSource");
static const char *const P_SCNAudioSource[] = {"w-B:positional:isPositional", "w-f:volume", "w-f:rate", "w-f:reverbBlend", "w-B:loops", "w-B:shouldStream", 0};
static const char *const M_SCNAudioSource[] = {"-initWithFileNamed:|o|name", "-initWithURL:|o|url", "+audioSourceNamed:|o|fileName", 0};
cx_class_t SCNAvoidOccluderConstraint_c __asm__("OBJC_CLASS_$_SCNAvoidOccluderConstraint"), SCNAvoidOccluderConstraint_m __asm__("OBJC_METACLASS_$_SCNAvoidOccluderConstraint");
static const char *const P_SCNAvoidOccluderConstraint[] = {"w-o:delegate", "w-o:target", "w-Q:occluderCategoryBitMask", "w-d:bias", 0};
static const char *const M_SCNAvoidOccluderConstraint[] = {"+avoidOccluderConstraintWithTarget:|o|target", 0};
cx_class_t SCNBillboardConstraint_c __asm__("OBJC_CLASS_$_SCNBillboardConstraint"), SCNBillboardConstraint_m __asm__("OBJC_METACLASS_$_SCNBillboardConstraint");
static const char *const P_SCNBillboardConstraint[] = {"w-Q:freeAxes", 0};
static const char *const M_SCNBillboardConstraint[] = {"+billboardConstraint||", 0};
cx_class_t SCNBox_c __asm__("OBJC_CLASS_$_SCNBox"), SCNBox_m __asm__("OBJC_METACLASS_$_SCNBox");
static const char *const P_SCNBox[] = {"w-d:width", "w-d:height", "w-d:length", "w-d:chamferRadius", "w-q:widthSegmentCount", "w-q:heightSegmentCount", "w-q:lengthSegmentCount", "w-q:chamferSegmentCount", 0};
static const char *const M_SCNBox[] = {"+boxWithWidth:height:length:chamferRadius:|dddd|width,height,length,chamferRadius", 0};
cx_class_t SCNCameraController_c __asm__("OBJC_CLASS_$_SCNCameraController"), SCNCameraController_m __asm__("OBJC_METACLASS_$_SCNCameraController");
static const char *const P_SCNCameraController[] = {"w-o:delegate", "w-o:pointOfView", "w-q:interactionMode", "w-3:target", "w-B:automaticTarget", "w-3:worldUp", "w-B:inertiaEnabled", "w-f:inertiaFriction", "r-B:inertiaRunning:isInertiaRunning", "w-f:minimumVerticalAngle", "w-f:maximumVerticalAngle", "w-f:minimumHorizontalAngle", "w-f:maximumHorizontalAngle", 0};
static const char *const M_SCNCameraController[] = {0};
cx_class_t SCNCapsule_c __asm__("OBJC_CLASS_$_SCNCapsule"), SCNCapsule_m __asm__("OBJC_METACLASS_$_SCNCapsule");
static const char *const P_SCNCapsule[] = {"w-d:capRadius", "w-d:height", "w-q:radialSegmentCount", "w-q:heightSegmentCount", "w-q:capSegmentCount", 0};
static const char *const M_SCNCapsule[] = {"+capsuleWithCapRadius:height:|dd|capRadius,height", 0};
cx_class_t SCNCone_c __asm__("OBJC_CLASS_$_SCNCone"), SCNCone_m __asm__("OBJC_METACLASS_$_SCNCone");
static const char *const P_SCNCone[] = {"w-d:topRadius", "w-d:bottomRadius", "w-d:height", "w-q:radialSegmentCount", "w-q:heightSegmentCount", 0};
static const char *const M_SCNCone[] = {"+coneWithTopRadius:bottomRadius:height:|ddd|topRadius,bottomRadius,height", 0};
cx_class_t SCNCylinder_c __asm__("OBJC_CLASS_$_SCNCylinder"), SCNCylinder_m __asm__("OBJC_METACLASS_$_SCNCylinder");
static const char *const P_SCNCylinder[] = {"w-d:radius", "w-d:height", "w-q:radialSegmentCount", "w-q:heightSegmentCount", 0};
static const char *const M_SCNCylinder[] = {"+cylinderWithRadius:height:|dd|radius,height", 0};
cx_class_t SCNDistanceConstraint_c __asm__("OBJC_CLASS_$_SCNDistanceConstraint"), SCNDistanceConstraint_m __asm__("OBJC_METACLASS_$_SCNDistanceConstraint");
static const char *const P_SCNDistanceConstraint[] = {"w-o:target", "w-d:minimumDistance", "w-d:maximumDistance", 0};
static const char *const M_SCNDistanceConstraint[] = {"+distanceConstraintWithTarget:|o|target", 0};
cx_class_t SCNGeometryElement_c __asm__("OBJC_CLASS_$_SCNGeometryElement"), SCNGeometryElement_m __asm__("OBJC_METACLASS_$_SCNGeometryElement");
static const char *const P_SCNGeometryElement[] = {"r-o:data", "r-q:primitiveType", "r-q:primitiveCount", "r-B:interleavedIndicesChannels:hasInterleavedIndicesChannels", "r-q:indicesChannelCount", "r-q:bytesPerIndex", "w-R:primitiveRange", "w-d:pointSize", "w-d:minimumPointScreenSpaceRadius", "w-d:maximumPointScreenSpaceRadius", 0};
static const char *const M_SCNGeometryElement[] = {"+geometryElementWithMDLSubmesh:|o|mdlSubMesh", "+geometryElementWithData:primitiveType:primitiveCount:bytesPerIndex:|oqqq|data,primitiveType,primitiveCount,bytesPerIndex", "+geometryElementWithBuffer:primitiveType:primitiveCount:bytesPerIndex:|oqqq|buffer,primitiveType,primitiveCount,bytesPerIndex", 0};
cx_class_t SCNGeometrySource_c __asm__("OBJC_CLASS_$_SCNGeometrySource"), SCNGeometrySource_m __asm__("OBJC_METACLASS_$_SCNGeometrySource");
static const char *const P_SCNGeometrySource[] = {"r-o:data", "r-o:semantic", "r-q:vectorCount", "r-B:floatComponents", "r-q:componentsPerVector", "r-q:bytesPerComponent", "r-q:dataOffset", "r-q:dataStride", 0};
static const char *const M_SCNGeometrySource[] = {"+geometrySourceWithVertices:count:|oq|vertices,count", "+geometrySourceWithNormals:count:|oq|normals,count", "+geometrySourceWithTextureCoordinates:count:|oq|texcoord,count", 0};
cx_class_t SCNGeometryTessellator_c __asm__("OBJC_CLASS_$_SCNGeometryTessellator"), SCNGeometryTessellator_m __asm__("OBJC_METACLASS_$_SCNGeometryTessellator");
static const char *const P_SCNGeometryTessellator[] = {"w-d:tessellationFactorScale", "w-Q:tessellationPartitionMode", "w-B:adaptive:isAdaptive", "w-B:screenSpace:isScreenSpace", "w-d:edgeTessellationFactor", "w-d:insideTessellationFactor", "w-d:maximumEdgeLength", "w-q:smoothingMode", 0};
static const char *const M_SCNGeometryTessellator[] = {0};
cx_class_t SCNHitTestResult_c __asm__("OBJC_CLASS_$_SCNHitTestResult"), SCNHitTestResult_m __asm__("OBJC_METACLASS_$_SCNHitTestResult");
static const char *const P_SCNHitTestResult[] = {"r-o:node", "r-q:geometryIndex", "r-q:faceIndex", "r-3:localCoordinates", "r-3:worldCoordinates", "r-3:localNormal", "r-3:worldNormal", "r-o:boneNode", 0};
static const char *const M_SCNHitTestResult[] = {0};
cx_class_t SCNIKConstraint_c __asm__("OBJC_CLASS_$_SCNIKConstraint"), SCNIKConstraint_m __asm__("OBJC_METACLASS_$_SCNIKConstraint");
static const char *const P_SCNIKConstraint[] = {"r-o:chainRootNode", "w-3:targetPosition", 0};
static const char *const M_SCNIKConstraint[] = {"-initWithChainRootNode:|o|chainRootNode", "+inverseKinematicsConstraintWithChainRootNode:|o|chainRootNode", 0};
cx_class_t SCNLayer_c __asm__("OBJC_CLASS_$_SCNLayer"), SCNLayer_m __asm__("OBJC_METACLASS_$_SCNLayer");
static const char *const P_SCNLayer[] = {"w-o:scene", 0};
static const char *const M_SCNLayer[] = {0};
cx_class_t SCNLevelOfDetail_c __asm__("OBJC_CLASS_$_SCNLevelOfDetail"), SCNLevelOfDetail_m __asm__("OBJC_METACLASS_$_SCNLevelOfDetail");
static const char *const P_SCNLevelOfDetail[] = {"r-o:geometry", "r-d:screenSpaceRadius", "r-d:worldSpaceDistance", 0};
static const char *const M_SCNLevelOfDetail[] = {"+levelOfDetailWithGeometry:screenSpaceRadius:|od|geometry,radius", "+levelOfDetailWithGeometry:worldSpaceDistance:|od|geometry,distance", 0};
cx_class_t SCNLookAtConstraint_c __asm__("OBJC_CLASS_$_SCNLookAtConstraint"), SCNLookAtConstraint_m __asm__("OBJC_METACLASS_$_SCNLookAtConstraint");
static const char *const P_SCNLookAtConstraint[] = {"w-o:target", "w-3:targetOffset", "w-3:localFront", "w-3:worldUp", "w-B:gimbalLockEnabled", 0};
static const char *const M_SCNLookAtConstraint[] = {"+lookAtConstraintWithTarget:|o|target", 0};
cx_class_t SCNMaterialProperty_c __asm__("OBJC_CLASS_$_SCNMaterialProperty"), SCNMaterialProperty_m __asm__("OBJC_METACLASS_$_SCNMaterialProperty");
static const char *const P_SCNMaterialProperty[] = {"w-o:contents", "w-d:intensity", "w-q:minificationFilter", "w-q:magnificationFilter", "w-q:mipFilter", "w-q:wrapS", "w-q:wrapT", "w-q:mappingChannel", "w-q:textureComponents", "w-d:maxAnisotropy", "w-o:borderColor", 0};
static const char *const M_SCNMaterialProperty[] = {"+materialPropertyWithContents:|o|contents", 0};
cx_class_t SCNMorpher_c __asm__("OBJC_CLASS_$_SCNMorpher"), SCNMorpher_m __asm__("OBJC_METACLASS_$_SCNMorpher");
static const char *const P_SCNMorpher[] = {"wco:targets", "w-o:weights", "w-q:calculationMode", "w-B:unifiesNormals", 0};
static const char *const M_SCNMorpher[] = {0};
cx_class_t SCNPhysicsBehavior_c __asm__("OBJC_CLASS_$_SCNPhysicsBehavior"), SCNPhysicsBehavior_m __asm__("OBJC_METACLASS_$_SCNPhysicsBehavior");
static const char *const P_SCNPhysicsBehavior[] = {0};
static const char *const M_SCNPhysicsBehavior[] = {0};
cx_class_t SCNPhysicsBallSocketJoint_c __asm__("OBJC_CLASS_$_SCNPhysicsBallSocketJoint"), SCNPhysicsBallSocketJoint_m __asm__("OBJC_METACLASS_$_SCNPhysicsBallSocketJoint");
static const char *const P_SCNPhysicsBallSocketJoint[] = {"r-o:bodyA", "w-3:anchorA", "r-o:bodyB", "w-3:anchorB", 0};
static const char *const M_SCNPhysicsBallSocketJoint[] = {0};
cx_class_t SCNPhysicsBody_c __asm__("OBJC_CLASS_$_SCNPhysicsBody"), SCNPhysicsBody_m __asm__("OBJC_METACLASS_$_SCNPhysicsBody");
static const char *const P_SCNPhysicsBody[] = {"w-q:type", "w-d:mass", "w-3:momentOfInertia", "w-B:usesDefaultMomentOfInertia", "w-d:charge", "w-d:friction", "w-d:restitution", "w-d:rollingFriction", "w-o:physicsShape", "r-B:isResting", "w-B:allowsResting", "w-3:velocity", "w-4:angularVelocity", "w-d:damping", "w-d:angularDamping", "w-3:velocityFactor", "w-3:angularVelocityFactor", "w-Q:categoryBitMask", "w-Q:collisionBitMask", "w-Q:contactTestBitMask", "w-B:affectedByGravity:isAffectedByGravity", "w-d:continuousCollisionDetectionThreshold", "w-3:centerOfMassOffset", "w-d:linearRestingThreshold", "w-d:angularRestingThreshold", 0};
static const char *const M_SCNPhysicsBody[] = {"+staticBody||", "+dynamicBody||", "+kinematicBody||", "+bodyWithType:shape:|qo|type,shape", 0};
cx_class_t SCNPhysicsConeTwistJoint_c __asm__("OBJC_CLASS_$_SCNPhysicsConeTwistJoint"), SCNPhysicsConeTwistJoint_m __asm__("OBJC_METACLASS_$_SCNPhysicsConeTwistJoint");
static const char *const P_SCNPhysicsConeTwistJoint[] = {"r-o:bodyA", "r-o:bodyB", "w-d:maximumAngularLimit1", "w-d:maximumAngularLimit2", "w-d:maximumTwistAngle", 0};
static const char *const M_SCNPhysicsConeTwistJoint[] = {0};
cx_class_t SCNPhysicsContact_c __asm__("OBJC_CLASS_$_SCNPhysicsContact"), SCNPhysicsContact_m __asm__("OBJC_METACLASS_$_SCNPhysicsContact");
static const char *const P_SCNPhysicsContact[] = {"r-o:nodeA", "r-o:nodeB", "r-3:contactPoint", "r-3:contactNormal", "r-d:collisionImpulse", "r-d:penetrationDistance", "r-d:sweepTestFraction", 0};
static const char *const M_SCNPhysicsContact[] = {0};
cx_class_t SCNPhysicsField_c __asm__("OBJC_CLASS_$_SCNPhysicsField"), SCNPhysicsField_m __asm__("OBJC_METACLASS_$_SCNPhysicsField");
static const char *const P_SCNPhysicsField[] = {"w-d:strength", "w-d:falloffExponent", "w-d:minimumDistance", "w-B:active:isActive", "w-B:exclusive:isExclusive", "w-3:halfExtent", "w-B:usesEllipsoidalExtent", "w-q:scope", "w-3:offset", "w-3:direction", "w-Q:categoryBitMask", 0};
static const char *const M_SCNPhysicsField[] = {"+dragField||", "+vortexField||", "+radialGravityField||", "+linearGravityField||", "+noiseFieldWithSmoothness:animationSpeed:|dd|smoothness,speed", "+turbulenceFieldWithSmoothness:animationSpeed:|dd|smoothness,speed", "+springField||", "+electricField||", "+magneticField||", 0};
cx_class_t SCNPhysicsHingeJoint_c __asm__("OBJC_CLASS_$_SCNPhysicsHingeJoint"), SCNPhysicsHingeJoint_m __asm__("OBJC_METACLASS_$_SCNPhysicsHingeJoint");
static const char *const P_SCNPhysicsHingeJoint[] = {"r-o:bodyA", "w-3:axisA", "w-3:anchorA", "r-o:bodyB", "w-3:axisB", "w-3:anchorB", 0};
static const char *const M_SCNPhysicsHingeJoint[] = {0};
cx_class_t SCNPhysicsShape_c __asm__("OBJC_CLASS_$_SCNPhysicsShape"), SCNPhysicsShape_m __asm__("OBJC_METACLASS_$_SCNPhysicsShape");
static const char *const P_SCNPhysicsShape[] = {"r-o:options", "r-o:sourceObject", "r-o:transforms", 0};
static const char *const M_SCNPhysicsShape[] = {"+shapeWithGeometry:options:|oo|geometry,options", "+shapeWithNode:options:|oo|node,options", "+shapeWithShapes:transforms:|oo|shapes,transforms", 0};
cx_class_t SCNPhysicsSliderJoint_c __asm__("OBJC_CLASS_$_SCNPhysicsSliderJoint"), SCNPhysicsSliderJoint_m __asm__("OBJC_METACLASS_$_SCNPhysicsSliderJoint");
static const char *const P_SCNPhysicsSliderJoint[] = {"r-o:bodyA", "w-3:axisA", "w-3:anchorA", "r-o:bodyB", "w-3:axisB", "w-3:anchorB", "w-d:minimumLinearLimit", "w-d:maximumLinearLimit", "w-d:minimumAngularLimit", "w-d:maximumAngularLimit", "w-d:motorTargetLinearVelocity", "w-d:motorMaximumForce", "w-d:motorTargetAngularVelocity", "w-d:motorMaximumTorque", 0};
static const char *const M_SCNPhysicsSliderJoint[] = {0};
cx_class_t SCNPhysicsVehicle_c __asm__("OBJC_CLASS_$_SCNPhysicsVehicle"), SCNPhysicsVehicle_m __asm__("OBJC_METACLASS_$_SCNPhysicsVehicle");
static const char *const P_SCNPhysicsVehicle[] = {"r-d:speedInKilometersPerHour", "r-o:wheels", "r-o:chassisBody", 0};
static const char *const M_SCNPhysicsVehicle[] = {"+vehicleWithChassisBody:wheels:|oo|chassisBody,wheels", 0};
cx_class_t SCNPhysicsVehicleWheel_c __asm__("OBJC_CLASS_$_SCNPhysicsVehicleWheel"), SCNPhysicsVehicleWheel_m __asm__("OBJC_METACLASS_$_SCNPhysicsVehicleWheel");
static const char *const P_SCNPhysicsVehicleWheel[] = {"r-o:node", "w-d:suspensionStiffness", "w-d:suspensionCompression", "w-d:suspensionDamping", "w-d:maximumSuspensionTravel", "w-d:frictionSlip", "w-d:maximumSuspensionForce", "w-3:connectionPosition", "w-3:steeringAxis", "w-3:axle", "w-d:radius", "w-d:suspensionRestLength", 0};
static const char *const M_SCNPhysicsVehicleWheel[] = {"+wheelWithNode:|o|node", 0};
cx_class_t SCNPhysicsWorld_c __asm__("OBJC_CLASS_$_SCNPhysicsWorld"), SCNPhysicsWorld_m __asm__("OBJC_METACLASS_$_SCNPhysicsWorld");
static const char *const P_SCNPhysicsWorld[] = {"w-3:gravity", "w-d:speed", "w-d:timeStep", "w-o:contactDelegate", "r-o:allBehaviors", 0};
static const char *const M_SCNPhysicsWorld[] = {0};
cx_class_t SCNProgram_c __asm__("OBJC_CLASS_$_SCNProgram"), SCNProgram_m __asm__("OBJC_METACLASS_$_SCNProgram");
static const char *const P_SCNProgram[] = {"wco:vertexShader", "wco:fragmentShader", "wco:tessellationControlShader", "wco:tessellationEvaluationShader", "wco:geometryShader", "wco:vertexFunctionName", "wco:fragmentFunctionName", "w-B:opaque:isOpaque", "w-o:delegate", "w-o:library", 0};
static const char *const M_SCNProgram[] = {"+program||", 0};
cx_class_t SCNPyramid_c __asm__("OBJC_CLASS_$_SCNPyramid"), SCNPyramid_m __asm__("OBJC_METACLASS_$_SCNPyramid");
static const char *const P_SCNPyramid[] = {"w-d:width", "w-d:height", "w-d:length", "w-q:widthSegmentCount", "w-q:heightSegmentCount", "w-q:lengthSegmentCount", 0};
static const char *const M_SCNPyramid[] = {"+pyramidWithWidth:height:length:|ddd|width,height,length", 0};
cx_class_t SCNReferenceNode_c __asm__("OBJC_CLASS_$_SCNReferenceNode"), SCNReferenceNode_m __asm__("OBJC_METACLASS_$_SCNReferenceNode");
static const char *const P_SCNReferenceNode[] = {"wco:referenceURL", "w-q:loadingPolicy", "r-B:loaded:isLoaded", 0};
static const char *const M_SCNReferenceNode[] = {"-initWithURL:|o|referenceURL", "+referenceNodeWithURL:|o|referenceURL", 0};
cx_class_t SCNRenderer_c __asm__("OBJC_CLASS_$_SCNRenderer"), SCNRenderer_m __asm__("OBJC_METACLASS_$_SCNRenderer");
static const char *const P_SCNRenderer[] = {"w-o:scene", "r-d:nextFrameTime", 0};
static const char *const M_SCNRenderer[] = {"+rendererWithDevice:options:|oo|device,options", 0};
cx_class_t SCNReplicatorConstraint_c __asm__("OBJC_CLASS_$_SCNReplicatorConstraint"), SCNReplicatorConstraint_m __asm__("OBJC_METACLASS_$_SCNReplicatorConstraint");
static const char *const P_SCNReplicatorConstraint[] = {"w-o:target", "w-B:replicatesOrientation", "w-B:replicatesPosition", "w-B:replicatesScale", "w-4:orientationOffset", "w-3:positionOffset", "w-3:scaleOffset", 0};
static const char *const M_SCNReplicatorConstraint[] = {"+replicatorConstraintWithTarget:|o|target", 0};
cx_class_t SCNSceneSource_c __asm__("OBJC_CLASS_$_SCNSceneSource"), SCNSceneSource_m __asm__("OBJC_METACLASS_$_SCNSceneSource");
static const char *const P_SCNSceneSource[] = {"r-o:url", "r-o:data", 0};
static const char *const M_SCNSceneSource[] = {"+sceneSourceWithURL:options:|oo|url,options", "+sceneSourceWithData:options:|oo|data,options", "-initWithURL:options:|oo|url,options", "-initWithData:options:|oo|data,options", 0};
cx_class_t SCNShape_c __asm__("OBJC_CLASS_$_SCNShape"), SCNShape_m __asm__("OBJC_METACLASS_$_SCNShape");
static const char *const P_SCNShape[] = {"wco:path", "w-d:extrusionDepth", "w-q:chamferMode", "w-d:chamferRadius", "wco:chamferProfile", 0};
static const char *const M_SCNShape[] = {"+shapeWithPath:extrusionDepth:|od|path,extrusionDepth", 0};
cx_class_t SCNSkinner_c __asm__("OBJC_CLASS_$_SCNSkinner"), SCNSkinner_m __asm__("OBJC_METACLASS_$_SCNSkinner");
static const char *const P_SCNSkinner[] = {"w-o:skeleton", "w-o:baseGeometry", "r-o:boneInverseBindTransforms", "r-o:bones", "r-o:boneWeights", "r-o:boneIndices", 0};
static const char *const M_SCNSkinner[] = {0};
cx_class_t SCNSliderConstraint_c __asm__("OBJC_CLASS_$_SCNSliderConstraint"), SCNSliderConstraint_m __asm__("OBJC_METACLASS_$_SCNSliderConstraint");
static const char *const P_SCNSliderConstraint[] = {"w-Q:collisionCategoryBitMask", "w-d:radius", "w-3:offset", 0};
static const char *const M_SCNSliderConstraint[] = {"+sliderConstraint||", 0};
cx_class_t SCNSphere_c __asm__("OBJC_CLASS_$_SCNSphere"), SCNSphere_m __asm__("OBJC_METACLASS_$_SCNSphere");
static const char *const P_SCNSphere[] = {"w-d:radius", "w-B:geodesic:isGeodesic", "w-q:segmentCount", 0};
static const char *const M_SCNSphere[] = {"+sphereWithRadius:|d|radius", 0};
cx_class_t SCNTechnique_c __asm__("OBJC_CLASS_$_SCNTechnique"), SCNTechnique_m __asm__("OBJC_METACLASS_$_SCNTechnique");
static const char *const P_SCNTechnique[] = {"r-o:dictionaryRepresentation", "w-o:library", 0};
static const char *const M_SCNTechnique[] = {"+techniqueWithDictionary:|o|dictionary", "+techniqueBySequencingTechniques:|o|techniques", 0};
cx_class_t SCNText_c __asm__("OBJC_CLASS_$_SCNText"), SCNText_m __asm__("OBJC_METACLASS_$_SCNText");
static const char *const P_SCNText[] = {"w-d:extrusionDepth", "wco:string", "w-o:font", "w-B:wrapped:isWrapped", "w-4:containerFrame", "r-P:textSize", "wco:truncationMode", "wco:alignmentMode", "w-d:chamferRadius", "w-q:chamferSegmentCount", "wco:chamferProfile", "w-d:flatness", 0};
static const char *const M_SCNText[] = {"+textWithString:extrusionDepth:|od|string,extrusionDepth", 0};
cx_class_t SCNTimingFunction_c __asm__("OBJC_CLASS_$_SCNTimingFunction"), SCNTimingFunction_m __asm__("OBJC_METACLASS_$_SCNTimingFunction");
static const char *const P_SCNTimingFunction[] = {0};
static const char *const M_SCNTimingFunction[] = {"+functionWithTimingMode:|q|timingMode", "+functionWithCAMediaTimingFunction:|o|caTimingFunction", 0};
cx_class_t SCNTorus_c __asm__("OBJC_CLASS_$_SCNTorus"), SCNTorus_m __asm__("OBJC_METACLASS_$_SCNTorus");
static const char *const P_SCNTorus[] = {"w-d:ringRadius", "w-d:pipeRadius", "w-q:ringSegmentCount", "w-q:pipeSegmentCount", 0};
static const char *const M_SCNTorus[] = {"+torusWithRingRadius:pipeRadius:|dd|ringRadius,pipeRadius", 0};
cx_class_t SCNTransformConstraint_c __asm__("OBJC_CLASS_$_SCNTransformConstraint"), SCNTransformConstraint_m __asm__("OBJC_METACLASS_$_SCNTransformConstraint");
static const char *const P_SCNTransformConstraint[] = {0};
static const char *const M_SCNTransformConstraint[] = {"+transformConstraintInWorldSpace:withBlock:|Bk|world,block", "+positionConstraintInWorldSpace:withBlock:|Bk|world,block", "+orientationConstraintInWorldSpace:withBlock:|Bk|world,block", 0};
cx_class_t SCNTube_c __asm__("OBJC_CLASS_$_SCNTube"), SCNTube_m __asm__("OBJC_METACLASS_$_SCNTube");
static const char *const P_SCNTube[] = {"w-d:innerRadius", "w-d:outerRadius", "w-d:height", "w-q:radialSegmentCount", "w-q:heightSegmentCount", 0};
static const char *const M_SCNTube[] = {"+tubeWithInnerRadius:outerRadius:height:|ddd|innerRadius,outerRadius,height", 0};

/* ---------------------------------------------------------------- ScreenCaptureKit */
cx_class_t SCClipBufferingOutput_c __asm__("OBJC_CLASS_$_SCClipBufferingOutput"), SCClipBufferingOutput_m __asm__("OBJC_METACLASS_$_SCClipBufferingOutput");
static const char *const P_SCClipBufferingOutput[] = {0};
static const char *const M_SCClipBufferingOutput[] = {"-initWithDelegate:|o|delegate", 0};
cx_class_t SCRecordingEditor_c __asm__("OBJC_CLASS_$_SCRecordingEditor"), SCRecordingEditor_m __asm__("OBJC_METACLASS_$_SCRecordingEditor");
static const char *const P_SCRecordingEditor[] = {"w-o:delegate", 0};
static const char *const M_SCRecordingEditor[] = {"-initWithURL:|o|url", 0};
cx_class_t SCScreenshotConfiguration_c __asm__("OBJC_CLASS_$_SCScreenshotConfiguration"), SCScreenshotConfiguration_m __asm__("OBJC_METACLASS_$_SCScreenshotConfiguration");
static const char *const P_SCScreenshotConfiguration[] = {"w-q:width", "w-q:height", "w-B:showsCursor", "w-4:sourceRect", "w-4:destinationRect", "w-B:ignoreShadows", "w-B:ignoreClipping", "w-B:includeChildWindows", "w-q:displayIntent", "w-q:dynamicRange", "w-o:contentType", "w-o:fileURL", 0};
static const char *const M_SCScreenshotConfiguration[] = {0};
cx_class_t SCScreenshotOutput_c __asm__("OBJC_CLASS_$_SCScreenshotOutput"), SCScreenshotOutput_m __asm__("OBJC_METACLASS_$_SCScreenshotOutput");
static const char *const P_SCScreenshotOutput[] = {"w-o:fileURL", 0};
static const char *const M_SCScreenshotOutput[] = {0};
cx_class_t SCVideoEffectOutput_c __asm__("OBJC_CLASS_$_SCVideoEffectOutput"), SCVideoEffectOutput_m __asm__("OBJC_METACLASS_$_SCVideoEffectOutput");
static const char *const P_SCVideoEffectOutput[] = {"w-o:cameraDevice", 0};
static const char *const M_SCVideoEffectOutput[] = {"-initWithCameraDevice:|o|device", 0};

/* ---------------------------------------------------------------- ScreenSaver */
cx_class_t ScreenSaverDefaults_c __asm__("OBJC_CLASS_$_ScreenSaverDefaults"), ScreenSaverDefaults_m __asm__("OBJC_METACLASS_$_ScreenSaverDefaults");
static const char *const P_ScreenSaverDefaults[] = {0};
static const char *const M_ScreenSaverDefaults[] = {"+defaultsForModuleWithName:|o|inModuleName", 0};
cx_class_t ScreenSaverView_c __asm__("OBJC_CLASS_$_ScreenSaverView"), ScreenSaverView_m __asm__("OBJC_METACLASS_$_ScreenSaverView");
static const char *const P_ScreenSaverView[] = {"w-d:animationTimeInterval", "r-B:animating:isAnimating", "r-B:hasConfigureSheet", "r-o:configureSheet", "r-B:preview:isPreview", 0};
static const char *const M_ScreenSaverView[] = {0};

/* ---------------------------------------------------------------- SecurityInterface */
cx_class_t SFAuthorizationPluginView_c __asm__("OBJC_CLASS_$_SFAuthorizationPluginView"), SFAuthorizationPluginView_m __asm__("OBJC_METACLASS_$_SFAuthorizationPluginView");
static const char *const P_SFAuthorizationPluginView[] = {0};
static const char *const M_SFAuthorizationPluginView[] = {0};
cx_class_t SFAuthorizationView_c __asm__("OBJC_CLASS_$_SFAuthorizationView"), SFAuthorizationView_m __asm__("OBJC_METACLASS_$_SFAuthorizationView");
static const char *const P_SFAuthorizationView[] = {0};
static const char *const M_SFAuthorizationView[] = {0};
cx_class_t SFCertificateView_c __asm__("OBJC_CLASS_$_SFCertificateView"), SFCertificateView_m __asm__("OBJC_METACLASS_$_SFCertificateView");
static const char *const P_SFCertificateView[] = {0};
static const char *const M_SFCertificateView[] = {0};
cx_class_t SFKeychainSavePanel_c __asm__("OBJC_CLASS_$_SFKeychainSavePanel"), SFKeychainSavePanel_m __asm__("OBJC_METACLASS_$_SFKeychainSavePanel");
static const char *const P_SFKeychainSavePanel[] = {0};
static const char *const M_SFKeychainSavePanel[] = {"*sharedKeychainSavePanel||", 0};
cx_class_t SFKeychainSettingsPanel_c __asm__("OBJC_CLASS_$_SFKeychainSettingsPanel"), SFKeychainSettingsPanel_m __asm__("OBJC_METACLASS_$_SFKeychainSettingsPanel");
static const char *const P_SFKeychainSettingsPanel[] = {0};
static const char *const M_SFKeychainSettingsPanel[] = {"*sharedKeychainSettingsPanel||", 0};

/* ---------------------------------------------------------------- SecurityUI */
cx_class_t SFCertificatePresentation_c __asm__("OBJC_CLASS_$_SFCertificatePresentation"), SFCertificatePresentation_m __asm__("OBJC_METACLASS_$_SFCertificatePresentation");
static const char *const P_SFCertificatePresentation[] = {"wco:title", "wco:message", "wco:helpURL", 0};
static const char *const M_SFCertificatePresentation[] = {0};

/* ---------------------------------------------------------------- SensorKit */
cx_class_t SRDevice_c __asm__("OBJC_CLASS_$_SRDevice"), SRDevice_m __asm__("OBJC_METACLASS_$_SRDevice");
static const char *const P_SRDevice[] = {"rco:name", "rco:model", "rco:systemName", "rco:systemVersion", "rco:productType", 0};
static const char *const M_SRDevice[] = {0};
cx_class_t SRFetchRequest_c __asm__("OBJC_CLASS_$_SRFetchRequest"), SRFetchRequest_m __asm__("OBJC_METACLASS_$_SRFetchRequest");
static const char *const P_SRFetchRequest[] = {"w-d:from", "w-d:to", "w-o:device", 0};
static const char *const M_SRFetchRequest[] = {0};
cx_class_t SRFetchResult_c __asm__("OBJC_CLASS_$_SRFetchResult"), SRFetchResult_m __asm__("OBJC_METACLASS_$_SRFetchResult");
static const char *const P_SRFetchResult[] = {"r-d:timestamp", "r-o:sourceDevice", 0};
static const char *const M_SRFetchResult[] = {0};
cx_class_t SRSensorReader_c __asm__("OBJC_CLASS_$_SRSensorReader"), SRSensorReader_m __asm__("OBJC_METACLASS_$_SRSensorReader");
static const char *const P_SRSensorReader[] = {"r-q:authorizationStatus", "rco:sensor", "w-o:delegate", 0};
static const char *const M_SRSensorReader[] = {"-initWithSensor:|o|sensor", 0};
cx_class_t SRSourceDevice_c __asm__("OBJC_CLASS_$_SRSourceDevice"), SRSourceDevice_m __asm__("OBJC_METACLASS_$_SRSourceDevice");
static const char *const P_SRSourceDevice[] = {"rco:localIdentifier", "rco:manufacturer", "rco:model", "rco:hardwareVersion", "rco:firmwareVersion", 0};
static const char *const M_SRSourceDevice[] = {0};

/* ---------------------------------------------------------------- SharedWithYou */
cx_class_t SWAttributionView_c __asm__("OBJC_CLASS_$_SWAttributionView"), SWAttributionView_m __asm__("OBJC_METACLASS_$_SWAttributionView");
static const char *const P_SWAttributionView[] = {"w-o:highlight", "w-q:displayContext", "w-q:horizontalAlignment", "w-q:backgroundStyle", "w-d:preferredMaxLayoutWidth", "r-o:highlightMenu", "w-o:menuTitleForHideAction", "w-o:supplementalMenu", "w-B:enablesMarquee", 0};
static const char *const M_SWAttributionView[] = {0};
cx_class_t SWHighlight_c __asm__("OBJC_CLASS_$_SWHighlight"), SWHighlight_m __asm__("OBJC_METACLASS_$_SWHighlight");
static const char *const P_SWHighlight[] = {"rco:identifier", "rco:URL", 0};
static const char *const M_SWHighlight[] = {0};
cx_class_t SWCollaborationHighlight_c __asm__("OBJC_CLASS_$_SWCollaborationHighlight"), SWCollaborationHighlight_m __asm__("OBJC_METACLASS_$_SWCollaborationHighlight");
static const char *const P_SWCollaborationHighlight[] = {"rco:collaborationIdentifier", "rco:title", "rco:creationDate", "rco:contentType", 0};
static const char *const M_SWCollaborationHighlight[] = {0};
cx_class_t SWCollaborationView_c __asm__("OBJC_CLASS_$_SWCollaborationView"), SWCollaborationView_m __asm__("OBJC_METACLASS_$_SWCollaborationView");
static const char *const P_SWCollaborationView[] = {"w-o:cloudSharingDelegate", "w-Q:activeParticipantCount", "w-B:showsParticipantCount", "w-Q:pendingAccessRequestsCount", "w-o:delegate", "wco:headerTitle", "wco:headerSubtitle", "w-o:headerImage", "r-o:menuFormRepresentation", "w-o:cloudSharingServiceDelegate", "w-o:cloudSharingControllerDelegate", "wco:manageButtonTitle", 0};
static const char *const M_SWCollaborationView[] = {"-initWithItemProvider:|o|itemProvider", 0};
cx_class_t SWHighlightCenter_c __asm__("OBJC_CLASS_$_SWHighlightCenter"), SWHighlightCenter_m __asm__("OBJC_METACLASS_$_SWHighlightCenter");
static const char *const P_SWHighlightCenter[] = {"w-o:delegate", "rco:highlights", 0};
static const char *const M_SWHighlightCenter[] = {0};
cx_class_t SWHighlightChangeEvent_c __asm__("OBJC_CLASS_$_SWHighlightChangeEvent"), SWHighlightChangeEvent_m __asm__("OBJC_METACLASS_$_SWHighlightChangeEvent");
static const char *const P_SWHighlightChangeEvent[] = {"r-q:changeEventTrigger", "rco:highlightURL", 0};
static const char *const M_SWHighlightChangeEvent[] = {"-initWithHighlight:trigger:|oq|highlight,trigger", 0};
cx_class_t SWHighlightMembershipEvent_c __asm__("OBJC_CLASS_$_SWHighlightMembershipEvent"), SWHighlightMembershipEvent_m __asm__("OBJC_METACLASS_$_SWHighlightMembershipEvent");
static const char *const P_SWHighlightMembershipEvent[] = {"r-q:membershipEventTrigger", 0};
static const char *const M_SWHighlightMembershipEvent[] = {"-initWithHighlight:trigger:|oq|highlight,trigger", 0};
cx_class_t SWHighlightMentionEvent_c __asm__("OBJC_CLASS_$_SWHighlightMentionEvent"), SWHighlightMentionEvent_m __asm__("OBJC_METACLASS_$_SWHighlightMentionEvent");
static const char *const P_SWHighlightMentionEvent[] = {"r-o:mentionedPersonHandle", 0};
static const char *const M_SWHighlightMentionEvent[] = {"-initWithHighlight:mentionedPersonCloudKitShareHandle:|oo|highlight,handle", "-initWithHighlight:mentionedPersonIdentity:|oo|highlight,identity", 0};
cx_class_t SWHighlightPersistenceEvent_c __asm__("OBJC_CLASS_$_SWHighlightPersistenceEvent"), SWHighlightPersistenceEvent_m __asm__("OBJC_METACLASS_$_SWHighlightPersistenceEvent");
static const char *const P_SWHighlightPersistenceEvent[] = {"r-q:persistenceEventTrigger", 0};
static const char *const M_SWHighlightPersistenceEvent[] = {"-initWithHighlight:trigger:|oq|highlight,trigger", 0};
cx_class_t SWRemoveParticipantAlert_c __asm__("OBJC_CLASS_$_SWRemoveParticipantAlert"), SWRemoveParticipantAlert_m __asm__("OBJC_METACLASS_$_SWRemoveParticipantAlert");
static const char *const P_SWRemoveParticipantAlert[] = {0};
static const char *const M_SWRemoveParticipantAlert[] = {0};

/* ---------------------------------------------------------------- Social */
cx_class_t SLComposeServiceViewController_c __asm__("OBJC_CLASS_$_SLComposeServiceViewController"), SLComposeServiceViewController_m __asm__("OBJC_METACLASS_$_SLComposeServiceViewController");
static const char *const P_SLComposeServiceViewController[] = {"r-o:textView", "r-o:contentText", "wco:placeholder", "w-o:charactersRemaining", "w-o:autoCompletionViewController", 0};
static const char *const M_SLComposeServiceViewController[] = {0};
cx_class_t SLRequest_c __asm__("OBJC_CLASS_$_SLRequest"), SLRequest_m __asm__("OBJC_METACLASS_$_SLRequest");
static const char *const P_SLRequest[] = {"w-o:account", "r-q:requestMethod", "r-o:URL", "r-o:parameters", 0};
static const char *const M_SLRequest[] = {"+requestForServiceType:requestMethod:URL:parameters:|oqoo|serviceType,requestMethod,url,parameters", 0};

/* ---------------------------------------------------------------- SpriteKit */
cx_class_t SK3DNode_c __asm__("OBJC_CLASS_$_SK3DNode"), SK3DNode_m __asm__("OBJC_METACLASS_$_SK3DNode");
static const char *const P_SK3DNode[] = {"w-P:viewportSize", "w-o:scnScene", "w-d:sceneTime", "w-B:playing:isPlaying", "w-B:loops", "w-o:pointOfView", "w-B:autoenablesDefaultLighting", 0};
static const char *const M_SK3DNode[] = {"-initWithViewportSize:|P|viewportSize", "+nodeWithViewportSize:|P|viewportSize", 0};
cx_class_t SKAttribute_c __asm__("OBJC_CLASS_$_SKAttribute"), SKAttribute_m __asm__("OBJC_METACLASS_$_SKAttribute");
static const char *const P_SKAttribute[] = {"r-o:name", "r-q:type", 0};
static const char *const M_SKAttribute[] = {"+attributeWithName:type:|oq|name,type", "-initWithName:type:|oq|name,type", 0};
cx_class_t SKAttributeValue_c __asm__("OBJC_CLASS_$_SKAttributeValue"), SKAttributeValue_m __asm__("OBJC_METACLASS_$_SKAttributeValue");
static const char *const P_SKAttributeValue[] = {"w-f:floatValue", "w-f:vectorFloat3Value", 0};
static const char *const M_SKAttributeValue[] = {"+valueWithFloat:|f|value", "+valueWithVectorFloat3:|f|value", 0};
cx_class_t SKAudioNode_c __asm__("OBJC_CLASS_$_SKAudioNode"), SKAudioNode_m __asm__("OBJC_METACLASS_$_SKAudioNode");
static const char *const P_SKAudioNode[] = {"w-o:avAudioNode", "w-B:autoplayLooped", "w-B:positional:isPositional", 0};
static const char *const M_SKAudioNode[] = {"-initWithAVAudioNode:|o|node", "-initWithFileNamed:|o|name", "-initWithURL:|o|url", 0};
cx_class_t SKCameraNode_c __asm__("OBJC_CLASS_$_SKCameraNode"), SKCameraNode_m __asm__("OBJC_METACLASS_$_SKCameraNode");
static const char *const P_SKCameraNode[] = {0};
static const char *const M_SKCameraNode[] = {0};
cx_class_t SKConstraint_c __asm__("OBJC_CLASS_$_SKConstraint"), SKConstraint_m __asm__("OBJC_METACLASS_$_SKConstraint");
static const char *const P_SKConstraint[] = {"w-B:enabled", "w-o:referenceNode", 0};
static const char *const M_SKConstraint[] = {"+positionX:|o|range", "+positionY:|o|range", "+positionX:Y:|oo|xRange,yRange", "+distance:toNode:|oo|range,node", "+distance:toPoint:|oP|range,point", "+distance:toPoint:inNode:|oPo|range,point,node", "+zRotation:|o|zRange", "+orientToNode:offset:|oo|node,radians", "+orientToPoint:offset:|Po|point,radians", "+orientToPoint:inNode:offset:|Poo|point,node,radians", 0};
cx_class_t SKCropNode_c __asm__("OBJC_CLASS_$_SKCropNode"), SKCropNode_m __asm__("OBJC_METACLASS_$_SKCropNode");
static const char *const P_SKCropNode[] = {"w-o:maskNode", 0};
static const char *const M_SKCropNode[] = {0};
cx_class_t SKFieldNode_c __asm__("OBJC_CLASS_$_SKFieldNode"), SKFieldNode_m __asm__("OBJC_METACLASS_$_SKFieldNode");
static const char *const P_SKFieldNode[] = {"w-o:region", "w-f:strength", "w-f:falloff", "w-f:minimumRadius", "w-B:enabled", "w-B:exclusive", "w-I:categoryBitMask", "w-f:direction", "w-f:smoothness", "w-f:animationSpeed", "w-o:texture", 0};
static const char *const M_SKFieldNode[] = {"+dragField||", "+vortexField||", "+radialGravityField||", "+linearGravityFieldWithVector:|f|direction", "+velocityFieldWithVector:|f|direction", "+velocityFieldWithTexture:|o|velocityTexture", "+noiseFieldWithSmoothness:animationSpeed:|dd|smoothness,speed", "+turbulenceFieldWithSmoothness:animationSpeed:|dd|smoothness,speed", "+springField||", "+electricField||", "+magneticField||", 0};
cx_class_t SKLightNode_c __asm__("OBJC_CLASS_$_SKLightNode"), SKLightNode_m __asm__("OBJC_METACLASS_$_SKLightNode");
static const char *const P_SKLightNode[] = {"w-B:enabled", "w-o:lightColor", "w-o:ambientColor", "w-o:shadowColor", "w-d:falloff", "w-I:categoryBitMask", 0};
static const char *const M_SKLightNode[] = {0};
cx_class_t SKMutableTexture_c __asm__("OBJC_CLASS_$_SKMutableTexture"), SKMutableTexture_m __asm__("OBJC_METACLASS_$_SKMutableTexture");
static const char *const P_SKMutableTexture[] = {0};
static const char *const M_SKMutableTexture[] = {"-initWithSize:|P|size", "+mutableTextureWithSize:|P|size", "-initWithSize:pixelFormat:|Pi|size,format", 0};
cx_class_t SKPhysicsContact_c __asm__("OBJC_CLASS_$_SKPhysicsContact"), SKPhysicsContact_m __asm__("OBJC_METACLASS_$_SKPhysicsContact");
static const char *const P_SKPhysicsContact[] = {"r-o:bodyA", "r-o:bodyB", "r-P:contactPoint", "r-P:contactNormal", "r-d:collisionImpulse", 0};
static const char *const M_SKPhysicsContact[] = {0};
cx_class_t SKPhysicsJoint_c __asm__("OBJC_CLASS_$_SKPhysicsJoint"), SKPhysicsJoint_m __asm__("OBJC_METACLASS_$_SKPhysicsJoint");
static const char *const P_SKPhysicsJoint[] = {"w-o:bodyA", "w-o:bodyB", "r-P:reactionForce", "r-d:reactionTorque", 0};
static const char *const M_SKPhysicsJoint[] = {0};
cx_class_t SKPhysicsJointFixed_c __asm__("OBJC_CLASS_$_SKPhysicsJointFixed"), SKPhysicsJointFixed_m __asm__("OBJC_METACLASS_$_SKPhysicsJointFixed");
static const char *const P_SKPhysicsJointFixed[] = {0};
static const char *const M_SKPhysicsJointFixed[] = {"+jointWithBodyA:bodyB:anchor:|ooP|bodyA,bodyB,anchor", 0};
cx_class_t SKPhysicsJointLimit_c __asm__("OBJC_CLASS_$_SKPhysicsJointLimit"), SKPhysicsJointLimit_m __asm__("OBJC_METACLASS_$_SKPhysicsJointLimit");
static const char *const P_SKPhysicsJointLimit[] = {"w-d:maxLength", 0};
static const char *const M_SKPhysicsJointLimit[] = {"+jointWithBodyA:bodyB:anchorA:anchorB:|ooPP|bodyA,bodyB,anchorA,anchorB", 0};
cx_class_t SKPhysicsJointPin_c __asm__("OBJC_CLASS_$_SKPhysicsJointPin"), SKPhysicsJointPin_m __asm__("OBJC_METACLASS_$_SKPhysicsJointPin");
static const char *const P_SKPhysicsJointPin[] = {"w-B:shouldEnableLimits", "w-d:lowerAngleLimit", "w-d:upperAngleLimit", "w-d:frictionTorque", "w-d:rotationSpeed", 0};
static const char *const M_SKPhysicsJointPin[] = {"+jointWithBodyA:bodyB:anchor:|ooP|bodyA,bodyB,anchor", 0};
cx_class_t SKPhysicsJointSliding_c __asm__("OBJC_CLASS_$_SKPhysicsJointSliding"), SKPhysicsJointSliding_m __asm__("OBJC_METACLASS_$_SKPhysicsJointSliding");
static const char *const P_SKPhysicsJointSliding[] = {"w-B:shouldEnableLimits", "w-d:lowerDistanceLimit", "w-d:upperDistanceLimit", 0};
static const char *const M_SKPhysicsJointSliding[] = {"+jointWithBodyA:bodyB:anchor:axis:|ooPP|bodyA,bodyB,anchor,axis", 0};
cx_class_t SKPhysicsJointSpring_c __asm__("OBJC_CLASS_$_SKPhysicsJointSpring"), SKPhysicsJointSpring_m __asm__("OBJC_METACLASS_$_SKPhysicsJointSpring");
static const char *const P_SKPhysicsJointSpring[] = {"w-d:damping", "w-d:frequency", 0};
static const char *const M_SKPhysicsJointSpring[] = {"+jointWithBodyA:bodyB:anchorA:anchorB:|ooPP|bodyA,bodyB,anchorA,anchorB", 0};
cx_class_t SKPhysicsWorld_c __asm__("OBJC_CLASS_$_SKPhysicsWorld"), SKPhysicsWorld_m __asm__("OBJC_METACLASS_$_SKPhysicsWorld");
static const char *const P_SKPhysicsWorld[] = {"w-P:gravity", "w-d:speed", "w-o:contactDelegate", 0};
static const char *const M_SKPhysicsWorld[] = {0};
cx_class_t SKRange_c __asm__("OBJC_CLASS_$_SKRange"), SKRange_m __asm__("OBJC_METACLASS_$_SKRange");
static const char *const P_SKRange[] = {"w-d:lowerLimit", "w-d:upperLimit", 0};
static const char *const M_SKRange[] = {"-initWithLowerLimit:upperLimit:|dd|lower,upper", "+rangeWithLowerLimit:upperLimit:|dd|lower,upper", "+rangeWithLowerLimit:|d|lower", "+rangeWithUpperLimit:|d|upper", "+rangeWithConstantValue:|d|value", "+rangeWithValue:variance:|dd|value,variance", "+rangeWithNoLimits||", 0};
cx_class_t SKReachConstraints_c __asm__("OBJC_CLASS_$_SKReachConstraints"), SKReachConstraints_m __asm__("OBJC_METACLASS_$_SKReachConstraints");
static const char *const P_SKReachConstraints[] = {"w-d:lowerAngleLimit", "w-d:upperAngleLimit", 0};
static const char *const M_SKReachConstraints[] = {"-initWithLowerAngleLimit:upperAngleLimit:|dd|lowerAngleLimit,upperAngleLimit", 0};
cx_class_t SKReferenceNode_c __asm__("OBJC_CLASS_$_SKReferenceNode"), SKReferenceNode_m __asm__("OBJC_METACLASS_$_SKReferenceNode");
static const char *const P_SKReferenceNode[] = {0};
static const char *const M_SKReferenceNode[] = {"-initWithURL:|o|url", "-initWithFileNamed:|o|fileName", "+referenceNodeWithFileNamed:|o|fileName", "+referenceNodeWithURL:|o|referenceURL", 0};
cx_class_t SKRegion_c __asm__("OBJC_CLASS_$_SKRegion"), SKRegion_m __asm__("OBJC_METACLASS_$_SKRegion");
static const char *const P_SKRegion[] = {0};
static const char *const M_SKRegion[] = {"+infiniteRegion||", "-initWithRadius:|f|radius", "-initWithSize:|P|size", 0};
cx_class_t SKRenderer_c __asm__("OBJC_CLASS_$_SKRenderer"), SKRenderer_m __asm__("OBJC_METACLASS_$_SKRenderer");
static const char *const P_SKRenderer[] = {"w-o:scene", "w-B:ignoresSiblingOrder", "w-B:shouldCullNonVisibleNodes", "w-B:showsDrawCount", "w-B:showsNodeCount", "w-B:showsQuadCount", "w-B:showsPhysics", "w-B:showsFields", 0};
static const char *const M_SKRenderer[] = {"+rendererWithDevice:|o|device", 0};
cx_class_t SKShader_c __asm__("OBJC_CLASS_$_SKShader"), SKShader_m __asm__("OBJC_METACLASS_$_SKShader");
static const char *const P_SKShader[] = {"wco:source", "wco:uniforms", "wco:attributes", 0};
static const char *const M_SKShader[] = {"-initWithSource:|o|source", "-initWithSource:uniforms:|oo|source,uniforms", "+shader||", "+shaderWithSource:|o|source", "+shaderWithSource:uniforms:|oo|source,uniforms", "+shaderWithFileNamed:|o|name", 0};
cx_class_t SKTextureAtlas_c __asm__("OBJC_CLASS_$_SKTextureAtlas"), SKTextureAtlas_m __asm__("OBJC_METACLASS_$_SKTextureAtlas");
static const char *const P_SKTextureAtlas[] = {"r-o:textureNames", 0};
static const char *const M_SKTextureAtlas[] = {"+atlasNamed:|o|name", "+atlasWithDictionary:|o|properties", 0};
cx_class_t SKTileDefinition_c __asm__("OBJC_CLASS_$_SKTileDefinition"), SKTileDefinition_m __asm__("OBJC_METACLASS_$_SKTileDefinition");
static const char *const P_SKTileDefinition[] = {"wco:textures", "wco:normalTextures", "w-o:userData", "wco:name", "w-P:size", "w-d:timePerFrame", "w-Q:placementWeight", "w-Q:rotation", "w-B:flipVertically", "w-B:flipHorizontally", 0};
static const char *const M_SKTileDefinition[] = {"+tileDefinitionWithTexture:|o|texture", "+tileDefinitionWithTexture:size:|oP|texture,size", "+tileDefinitionWithTexture:normalTexture:size:|ooP|texture,normalTexture,size", "+tileDefinitionWithTextures:size:timePerFrame:|oPd|textures,size,timePerFrame", "+tileDefinitionWithTextures:normalTextures:size:timePerFrame:|ooPd|textures,normalTextures,size,timePerFrame", "-initWithTexture:|o|texture", "-initWithTexture:size:|oP|texture,size", "-initWithTexture:normalTexture:size:|ooP|texture,normalTexture,size", "-initWithTextures:size:timePerFrame:|oPd|textures,size,timePerFrame", "-initWithTextures:normalTextures:size:timePerFrame:|ooPd|textures,normalTextures,size,timePerFrame", 0};
cx_class_t SKTileGroup_c __asm__("OBJC_CLASS_$_SKTileGroup"), SKTileGroup_m __asm__("OBJC_METACLASS_$_SKTileGroup");
static const char *const P_SKTileGroup[] = {"wco:rules", "wco:name", 0};
static const char *const M_SKTileGroup[] = {"+tileGroupWithTileDefinition:|o|tileDefinition", "+tileGroupWithRules:|o|rules", "+emptyTileGroup||", "-initWithTileDefinition:|o|tileDefinition", "-initWithRules:|o|rules", 0};
cx_class_t SKTileGroupRule_c __asm__("OBJC_CLASS_$_SKTileGroupRule"), SKTileGroupRule_m __asm__("OBJC_METACLASS_$_SKTileGroupRule");
static const char *const P_SKTileGroupRule[] = {"w-Q:adjacency", "wco:tileDefinitions", "wco:name", 0};
static const char *const M_SKTileGroupRule[] = {"+tileGroupRuleWithAdjacency:tileDefinitions:|Qo|adjacency,tileDefinitions", "-initWithAdjacency:tileDefinitions:|Qo|adjacency,tileDefinitions", 0};
cx_class_t SKTileMapNode_c __asm__("OBJC_CLASS_$_SKTileMapNode"), SKTileMapNode_m __asm__("OBJC_METACLASS_$_SKTileMapNode");
static const char *const P_SKTileMapNode[] = {"w-Q:numberOfColumns", "w-Q:numberOfRows", "w-P:tileSize", "r-P:mapSize", "w-o:tileSet", "w-d:colorBlendFactor", "w-o:color", "w-q:blendMode", "w-P:anchorPoint", "w-o:shader", "wco:attributeValues", "w-I:lightingBitMask", "w-B:enableAutomapping", 0};
static const char *const M_SKTileMapNode[] = {"+tileMapNodeWithTileSet:columns:rows:tileSize:|oQQP|tileSet,columns,rows,tileSize", "+tileMapNodeWithTileSet:columns:rows:tileSize:fillWithTileGroup:|oQQPo|tileSet,columns,rows,tileSize,tileGroup", "+tileMapNodeWithTileSet:columns:rows:tileSize:tileGroupLayout:|oQQPo|tileSet,columns,rows,tileSize,tileGroupLayout", "-initWithTileSet:columns:rows:tileSize:|oQQP|tileSet,columns,rows,tileSize", "-initWithTileSet:columns:rows:tileSize:fillWithTileGroup:|oQQPo|tileSet,columns,rows,tileSize,tileGroup", "-initWithTileSet:columns:rows:tileSize:tileGroupLayout:|oQQPo|tileSet,columns,rows,tileSize,tileGroupLayout", 0};
cx_class_t SKTileSet_c __asm__("OBJC_CLASS_$_SKTileSet"), SKTileSet_m __asm__("OBJC_METACLASS_$_SKTileSet");
static const char *const P_SKTileSet[] = {"wco:tileGroups", "wco:name", "w-Q:type", "w-o:defaultTileGroup", "w-P:defaultTileSize", 0};
static const char *const M_SKTileSet[] = {"+tileSetWithTileGroups:|o|tileGroups", "+tileSetWithTileGroups:tileSetType:|oQ|tileGroups,tileSetType", "-initWithTileGroups:|o|tileGroups", "-initWithTileGroups:tileSetType:|oQ|tileGroups,tileSetType", "+tileSetNamed:|o|name", "+tileSetFromURL:|o|url", 0};
cx_class_t SKTransformNode_c __asm__("OBJC_CLASS_$_SKTransformNode"), SKTransformNode_m __asm__("OBJC_METACLASS_$_SKTransformNode");
static const char *const P_SKTransformNode[] = {"w-d:xRotation", "w-d:yRotation", 0};
static const char *const M_SKTransformNode[] = {0};
cx_class_t SKTransition_c __asm__("OBJC_CLASS_$_SKTransition"), SKTransition_m __asm__("OBJC_METACLASS_$_SKTransition");
static const char *const P_SKTransition[] = {"w-B:pausesIncomingScene", "w-B:pausesOutgoingScene", 0};
static const char *const M_SKTransition[] = {"+crossFadeWithDuration:|d|sec", "+fadeWithDuration:|d|sec", "+fadeWithColor:duration:|od|color,sec", "+flipHorizontalWithDuration:|d|sec", "+flipVerticalWithDuration:|d|sec", "+revealWithDirection:duration:|qd|direction,sec", "+moveInWithDirection:duration:|qd|direction,sec", "+pushWithDirection:duration:|qd|direction,sec", "+doorsOpenHorizontalWithDuration:|d|sec", "+doorsOpenVerticalWithDuration:|d|sec", "+doorsCloseHorizontalWithDuration:|d|sec", "+doorsCloseVerticalWithDuration:|d|sec", "+doorwayWithDuration:|d|sec", "+transitionWithCIFilter:duration:|od|filter,sec", 0};
cx_class_t SKUniform_c __asm__("OBJC_CLASS_$_SKUniform"), SKUniform_m __asm__("OBJC_METACLASS_$_SKUniform");
static const char *const P_SKUniform[] = {"r-o:name", "r-q:uniformType", "w-o:textureValue", "w-f:floatValue", "w-f:vectorFloat3Value", 0};
static const char *const M_SKUniform[] = {"+uniformWithName:|o|name", "+uniformWithName:texture:|oo|name,texture", "+uniformWithName:float:|of|name,value", "+uniformWithName:vectorFloat3:|of|name,value", "-initWithName:|o|name", "-initWithName:texture:|oo|name,texture", "-initWithName:float:|of|name,value", "-initWithName:vectorFloat3:|of|name,value", 0};
cx_class_t SKVideoNode_c __asm__("OBJC_CLASS_$_SKVideoNode"), SKVideoNode_m __asm__("OBJC_METACLASS_$_SKVideoNode");
static const char *const P_SKVideoNode[] = {"w-P:size", "w-P:anchorPoint", 0};
static const char *const M_SKVideoNode[] = {"+videoNodeWithAVPlayer:|o|player", "+videoNodeWithVideoFileNamed:|o|videoFile", "+videoNodeWithFileNamed:|o|videoFile", "+videoNodeWithVideoURL:|o|videoURL", "+videoNodeWithURL:|o|videoURL", "-initWithAVPlayer:|o|player", "-initWithVideoFileNamed:|o|videoFile", "-initWithFileNamed:|o|videoFile", "-initWithVideoURL:|o|url", "-initWithURL:|o|url", 0};
cx_class_t SKWarpGeometry_c __asm__("OBJC_CLASS_$_SKWarpGeometry"), SKWarpGeometry_m __asm__("OBJC_METACLASS_$_SKWarpGeometry");
static const char *const P_SKWarpGeometry[] = {0};
static const char *const M_SKWarpGeometry[] = {0};
cx_class_t SKWarpGeometryGrid_c __asm__("OBJC_CLASS_$_SKWarpGeometryGrid"), SKWarpGeometryGrid_m __asm__("OBJC_METACLASS_$_SKWarpGeometryGrid");
static const char *const P_SKWarpGeometryGrid[] = {"r-q:numberOfColumns", "r-q:numberOfRows", "r-q:vertexCount", 0};
static const char *const M_SKWarpGeometryGrid[] = {"+grid||", "+gridWithColumns:rows:|qq|cols,rows", 0};

/* ---------------------------------------------------------------- StoreKit */
cx_class_t SKArcadeService_c __asm__("OBJC_CLASS_$_SKArcadeService"), SKArcadeService_m __asm__("OBJC_METACLASS_$_SKArcadeService");
static const char *const P_SKArcadeService[] = {0};
static const char *const M_SKArcadeService[] = {0};
cx_class_t SKCloudServiceController_c __asm__("OBJC_CLASS_$_SKCloudServiceController"), SKCloudServiceController_m __asm__("OBJC_METACLASS_$_SKCloudServiceController");
static const char *const P_SKCloudServiceController[] = {0};
static const char *const M_SKCloudServiceController[] = {0};
cx_class_t SKProductStorePromotionController_c __asm__("OBJC_CLASS_$_SKProductStorePromotionController"), SKProductStorePromotionController_m __asm__("OBJC_METACLASS_$_SKProductStorePromotionController");
static const char *const P_SKProductStorePromotionController[] = {0};
static const char *const M_SKProductStorePromotionController[] = {"*defaultController||", 0};
cx_class_t SKProductSubscriptionPeriod_c __asm__("OBJC_CLASS_$_SKProductSubscriptionPeriod"), SKProductSubscriptionPeriod_m __asm__("OBJC_METACLASS_$_SKProductSubscriptionPeriod");
static const char *const P_SKProductSubscriptionPeriod[] = {"r-Q:numberOfUnits", "r-Q:unit", 0};
static const char *const M_SKProductSubscriptionPeriod[] = {0};
cx_class_t SKStoreProductViewController_c __asm__("OBJC_CLASS_$_SKStoreProductViewController"), SKStoreProductViewController_m __asm__("OBJC_METACLASS_$_SKStoreProductViewController");
static const char *const P_SKStoreProductViewController[] = {"w-o:delegate", 0};
static const char *const M_SKStoreProductViewController[] = {0};
cx_class_t SKStorefront_c __asm__("OBJC_CLASS_$_SKStorefront"), SKStorefront_m __asm__("OBJC_METACLASS_$_SKStorefront");
static const char *const P_SKStorefront[] = {"rco:countryCode", "rco:identifier", 0};
static const char *const M_SKStorefront[] = {0};

/* ---------------------------------------------------------------- Symbols */
cx_class_t NSSymbolEffect_c __asm__("OBJC_CLASS_$_NSSymbolEffect"), NSSymbolEffect_m __asm__("OBJC_METACLASS_$_NSSymbolEffect");
static const char *const P_NSSymbolEffect[] = {0};
static const char *const M_NSSymbolEffect[] = {0};
cx_class_t NSSymbolAppearEffect_c __asm__("OBJC_CLASS_$_NSSymbolAppearEffect"), NSSymbolAppearEffect_m __asm__("OBJC_METACLASS_$_NSSymbolAppearEffect");
static const char *const P_NSSymbolAppearEffect[] = {0};
static const char *const M_NSSymbolAppearEffect[] = {"+effect||", "+appearUpEffect||", "+appearDownEffect||", 0};
cx_class_t NSSymbolContentTransition_c __asm__("OBJC_CLASS_$_NSSymbolContentTransition"), NSSymbolContentTransition_m __asm__("OBJC_METACLASS_$_NSSymbolContentTransition");
static const char *const P_NSSymbolContentTransition[] = {0};
static const char *const M_NSSymbolContentTransition[] = {0};
cx_class_t NSSymbolAutomaticContentTransition_c __asm__("OBJC_CLASS_$_NSSymbolAutomaticContentTransition"), NSSymbolAutomaticContentTransition_m __asm__("OBJC_METACLASS_$_NSSymbolAutomaticContentTransition");
static const char *const P_NSSymbolAutomaticContentTransition[] = {0};
static const char *const M_NSSymbolAutomaticContentTransition[] = {"+transition||", 0};
cx_class_t NSSymbolBounceEffect_c __asm__("OBJC_CLASS_$_NSSymbolBounceEffect"), NSSymbolBounceEffect_m __asm__("OBJC_METACLASS_$_NSSymbolBounceEffect");
static const char *const P_NSSymbolBounceEffect[] = {0};
static const char *const M_NSSymbolBounceEffect[] = {"+effect||", "+bounceUpEffect||", "+bounceDownEffect||", 0};
cx_class_t NSSymbolBreatheEffect_c __asm__("OBJC_CLASS_$_NSSymbolBreatheEffect"), NSSymbolBreatheEffect_m __asm__("OBJC_METACLASS_$_NSSymbolBreatheEffect");
static const char *const P_NSSymbolBreatheEffect[] = {0};
static const char *const M_NSSymbolBreatheEffect[] = {"+effect||", "+breathePulseEffect||", "+breathePlainEffect||", 0};
cx_class_t NSSymbolDisappearEffect_c __asm__("OBJC_CLASS_$_NSSymbolDisappearEffect"), NSSymbolDisappearEffect_m __asm__("OBJC_METACLASS_$_NSSymbolDisappearEffect");
static const char *const P_NSSymbolDisappearEffect[] = {0};
static const char *const M_NSSymbolDisappearEffect[] = {"+effect||", "+disappearUpEffect||", "+disappearDownEffect||", 0};
cx_class_t NSSymbolDrawOffEffect_c __asm__("OBJC_CLASS_$_NSSymbolDrawOffEffect"), NSSymbolDrawOffEffect_m __asm__("OBJC_METACLASS_$_NSSymbolDrawOffEffect");
static const char *const P_NSSymbolDrawOffEffect[] = {0};
static const char *const M_NSSymbolDrawOffEffect[] = {"+effect||", 0};
cx_class_t NSSymbolDrawOnEffect_c __asm__("OBJC_CLASS_$_NSSymbolDrawOnEffect"), NSSymbolDrawOnEffect_m __asm__("OBJC_METACLASS_$_NSSymbolDrawOnEffect");
static const char *const P_NSSymbolDrawOnEffect[] = {0};
static const char *const M_NSSymbolDrawOnEffect[] = {"+effect||", 0};
cx_class_t NSSymbolEffectOptions_c __asm__("OBJC_CLASS_$_NSSymbolEffectOptions"), NSSymbolEffectOptions_m __asm__("OBJC_METACLASS_$_NSSymbolEffectOptions");
static const char *const P_NSSymbolEffectOptions[] = {0};
static const char *const M_NSSymbolEffectOptions[] = {"+options||", "+optionsWithRepeating||", "+optionsWithNonRepeating||", "+optionsWithRepeatCount:|q|count", "+optionsWithSpeed:|d|speed", "+optionsWithRepeatBehavior:|o|behavior", 0};
cx_class_t NSSymbolEffectOptionsRepeatBehavior_c __asm__("OBJC_CLASS_$_NSSymbolEffectOptionsRepeatBehavior"), NSSymbolEffectOptionsRepeatBehavior_m __asm__("OBJC_METACLASS_$_NSSymbolEffectOptionsRepeatBehavior");
static const char *const P_NSSymbolEffectOptionsRepeatBehavior[] = {0};
static const char *const M_NSSymbolEffectOptionsRepeatBehavior[] = {"+behaviorPeriodic||", "+behaviorPeriodicWithCount:|q|count", "+behaviorPeriodicWithDelay:|d|delay", "+behaviorPeriodicWithCount:delay:|qd|count,delay", "+behaviorContinuous||", 0};
cx_class_t NSSymbolMagicReplaceContentTransition_c __asm__("OBJC_CLASS_$_NSSymbolMagicReplaceContentTransition"), NSSymbolMagicReplaceContentTransition_m __asm__("OBJC_METACLASS_$_NSSymbolMagicReplaceContentTransition");
static const char *const P_NSSymbolMagicReplaceContentTransition[] = {0};
static const char *const M_NSSymbolMagicReplaceContentTransition[] = {0};
cx_class_t NSSymbolPulseEffect_c __asm__("OBJC_CLASS_$_NSSymbolPulseEffect"), NSSymbolPulseEffect_m __asm__("OBJC_METACLASS_$_NSSymbolPulseEffect");
static const char *const P_NSSymbolPulseEffect[] = {0};
static const char *const M_NSSymbolPulseEffect[] = {"+effect||", 0};
cx_class_t NSSymbolReplaceContentTransition_c __asm__("OBJC_CLASS_$_NSSymbolReplaceContentTransition"), NSSymbolReplaceContentTransition_m __asm__("OBJC_METACLASS_$_NSSymbolReplaceContentTransition");
static const char *const P_NSSymbolReplaceContentTransition[] = {0};
static const char *const M_NSSymbolReplaceContentTransition[] = {"+transition||", "+replaceDownUpTransition||", "+replaceUpUpTransition||", "+replaceOffUpTransition||", 0};
cx_class_t NSSymbolRotateEffect_c __asm__("OBJC_CLASS_$_NSSymbolRotateEffect"), NSSymbolRotateEffect_m __asm__("OBJC_METACLASS_$_NSSymbolRotateEffect");
static const char *const P_NSSymbolRotateEffect[] = {0};
static const char *const M_NSSymbolRotateEffect[] = {"+effect||", "+rotateClockwiseEffect||", "+rotateCounterClockwiseEffect||", 0};
cx_class_t NSSymbolScaleEffect_c __asm__("OBJC_CLASS_$_NSSymbolScaleEffect"), NSSymbolScaleEffect_m __asm__("OBJC_METACLASS_$_NSSymbolScaleEffect");
static const char *const P_NSSymbolScaleEffect[] = {0};
static const char *const M_NSSymbolScaleEffect[] = {"+effect||", "+scaleUpEffect||", "+scaleDownEffect||", 0};
cx_class_t NSSymbolVariableColorEffect_c __asm__("OBJC_CLASS_$_NSSymbolVariableColorEffect"), NSSymbolVariableColorEffect_m __asm__("OBJC_METACLASS_$_NSSymbolVariableColorEffect");
static const char *const P_NSSymbolVariableColorEffect[] = {0};
static const char *const M_NSSymbolVariableColorEffect[] = {"+effect||", 0};
cx_class_t NSSymbolWiggleEffect_c __asm__("OBJC_CLASS_$_NSSymbolWiggleEffect"), NSSymbolWiggleEffect_m __asm__("OBJC_METACLASS_$_NSSymbolWiggleEffect");
static const char *const P_NSSymbolWiggleEffect[] = {0};
static const char *const M_NSSymbolWiggleEffect[] = {"+effect||", "+wiggleClockwiseEffect||", "+wiggleCounterClockwiseEffect||", "+wiggleLeftEffect||", "+wiggleRightEffect||", "+wiggleUpEffect||", "+wiggleDownEffect||", "+wiggleForwardEffect||", "+wiggleBackwardEffect||", "+wiggleCustomAngleEffect:|d|angle", 0};

/* ---------------------------------------------------------------- SystemExtensions */
cx_class_t OSSystemExtensionInfo_c __asm__("OBJC_CLASS_$_OSSystemExtensionInfo"), OSSystemExtensionInfo_m __asm__("OBJC_METACLASS_$_OSSystemExtensionInfo");
static const char *const P_OSSystemExtensionInfo[] = {"rco:bundleIdentifier", "rco:bundleVersion", "rco:bundleShortVersion", 0};
static const char *const M_OSSystemExtensionInfo[] = {0};
cx_class_t OSSystemExtensionsWorkspace_c __asm__("OBJC_CLASS_$_OSSystemExtensionsWorkspace"), OSSystemExtensionsWorkspace_m __asm__("OBJC_METACLASS_$_OSSystemExtensionsWorkspace");
static const char *const P_OSSystemExtensionsWorkspace[] = {0};
static const char *const M_OSSystemExtensionsWorkspace[] = {0};

/* ---------------------------------------------------------------- UserNotifications */
cx_class_t UNLocationNotificationTrigger_c __asm__("OBJC_CLASS_$_UNLocationNotificationTrigger"), UNLocationNotificationTrigger_m __asm__("OBJC_METACLASS_$_UNLocationNotificationTrigger");
static const char *const P_UNLocationNotificationTrigger[] = {"rco:region", 0};
static const char *const M_UNLocationNotificationTrigger[] = {"+triggerWithRegion:repeats:|oB|region,repeats", 0};
cx_class_t UNNotificationAttributedMessageContext_c __asm__("OBJC_CLASS_$_UNNotificationAttributedMessageContext"), UNNotificationAttributedMessageContext_m __asm__("OBJC_METACLASS_$_UNNotificationAttributedMessageContext");
static const char *const P_UNNotificationAttributedMessageContext[] = {0};
static const char *const M_UNNotificationAttributedMessageContext[] = {"+contextWithSendMessageIntent:attributedContent:|oo|sendMessageIntent,attributedContent", 0};

/* ---------------------------------------------------------------- VideoSubscriberAccount */
cx_class_t VSAccountApplicationProvider_c __asm__("OBJC_CLASS_$_VSAccountApplicationProvider"), VSAccountApplicationProvider_m __asm__("OBJC_METACLASS_$_VSAccountApplicationProvider");
static const char *const P_VSAccountApplicationProvider[] = {"r-o:localizedDisplayName", "r-o:identifier", 0};
static const char *const M_VSAccountApplicationProvider[] = {"-initWithLocalizedDisplayName:identifier:|oo|localizedDisplayName,identifier", 0};
cx_class_t VSAccountManager_c __asm__("OBJC_CLASS_$_VSAccountManager"), VSAccountManager_m __asm__("OBJC_METACLASS_$_VSAccountManager");
static const char *const P_VSAccountManager[] = {"w-o:delegate", 0};
static const char *const M_VSAccountManager[] = {0};
cx_class_t VSAccountManagerResult_c __asm__("OBJC_CLASS_$_VSAccountManagerResult"), VSAccountManagerResult_m __asm__("OBJC_METACLASS_$_VSAccountManagerResult");
static const char *const P_VSAccountManagerResult[] = {0};
static const char *const M_VSAccountManagerResult[] = {0};
cx_class_t VSAccountMetadata_c __asm__("OBJC_CLASS_$_VSAccountMetadata"), VSAccountMetadata_m __asm__("OBJC_METACLASS_$_VSAccountMetadata");
static const char *const P_VSAccountMetadata[] = {"rco:accountProviderIdentifier", "rco:authenticationExpirationDate", "rco:verificationData", "rco:SAMLAttributeQueryResponse", "r-o:accountProviderResponse", 0};
static const char *const M_VSAccountMetadata[] = {0};
cx_class_t VSAccountMetadataRequest_c __asm__("OBJC_CLASS_$_VSAccountMetadataRequest"), VSAccountMetadataRequest_m __asm__("OBJC_METACLASS_$_VSAccountMetadataRequest");
static const char *const P_VSAccountMetadataRequest[] = {"wco:channelIdentifier", "wco:supportedAccountProviderIdentifiers", "wco:featuredAccountProviderIdentifiers", "wco:verificationToken", "w-B:includeAccountProviderIdentifier", "w-B:includeAuthenticationExpirationDate", "wco:localizedVideoTitle", "w-B:interruptionAllowed:isInterruptionAllowed", "w-B:forceAuthentication", "wco:attributeNames", "wco:supportedAuthenticationSchemes", "wco:accountProviderAuthenticationToken", "wco:applicationAccountProviders", 0};
static const char *const M_VSAccountMetadataRequest[] = {0};
cx_class_t VSAccountProviderResponse_c __asm__("OBJC_CLASS_$_VSAccountProviderResponse"), VSAccountProviderResponse_m __asm__("OBJC_METACLASS_$_VSAccountProviderResponse");
static const char *const P_VSAccountProviderResponse[] = {"rco:authenticationScheme", "rco:status", "rco:body", 0};
static const char *const M_VSAccountProviderResponse[] = {0};
cx_class_t VSAppleSubscription_c __asm__("OBJC_CLASS_$_VSAppleSubscription"), VSAppleSubscription_m __asm__("OBJC_METACLASS_$_VSAppleSubscription");
static const char *const P_VSAppleSubscription[] = {"w-o:customerID", "w-o:productCodes", 0};
static const char *const M_VSAppleSubscription[] = {"-initWithCustomerID:productCodes:|oo|customerID,productCodes", 0};
cx_class_t VSAutoSignInToken_c __asm__("OBJC_CLASS_$_VSAutoSignInToken"), VSAutoSignInToken_m __asm__("OBJC_METACLASS_$_VSAutoSignInToken");
static const char *const P_VSAutoSignInToken[] = {"r-q:authorization", "r-o:value", 0};
static const char *const M_VSAutoSignInToken[] = {0};
cx_class_t VSSubscription_c __asm__("OBJC_CLASS_$_VSSubscription"), VSSubscription_m __asm__("OBJC_METACLASS_$_VSSubscription");
static const char *const P_VSSubscription[] = {"wco:expirationDate", "w-q:accessLevel", "wco:tierIdentifiers", "wco:billingIdentifier", 0};
static const char *const M_VSSubscription[] = {0};
cx_class_t VSSubscriptionRegistrationCenter_c __asm__("OBJC_CLASS_$_VSSubscriptionRegistrationCenter"), VSSubscriptionRegistrationCenter_m __asm__("OBJC_METACLASS_$_VSSubscriptionRegistrationCenter");
static const char *const P_VSSubscriptionRegistrationCenter[] = {0};
static const char *const M_VSSubscriptionRegistrationCenter[] = {"*defaultSubscriptionRegistrationCenter||", 0};
cx_class_t VSUserAccount_c __asm__("OBJC_CLASS_$_VSUserAccount"), VSUserAccount_m __asm__("OBJC_METACLASS_$_VSUserAccount");
static const char *const P_VSUserAccount[] = {"wco:updateURL", "w-B:requiresSystemTrust", "w-o:accountProviderIdentifier", "wco:identifier", "w-q:accountType", "w-B:signedOut:isSignedOut", "wco:subscriptionBillingCycleEndDate", "wco:tierIdentifiers", "wco:billingIdentifier", "wco:authenticationData", "r-B:fromCurrentDevice:isFromCurrentDevice", "r-q:deviceCategory", "w-o:appleSubscription", 0};
static const char *const M_VSUserAccount[] = {"-initWithAccountType:updateURL:|qo|accountType,url", 0};
cx_class_t VSUserAccountManager_c __asm__("OBJC_CLASS_$_VSUserAccountManager"), VSUserAccountManager_m __asm__("OBJC_METACLASS_$_VSUserAccountManager");
static const char *const P_VSUserAccountManager[] = {0};
static const char *const M_VSUserAccountManager[] = {0};

static const ft_class_t FT_TAB[] = {
    {&AVMusicEvent_c, &AVMusicEvent_m, "AVMusicEvent", "NSObject", P_AVMusicEvent, M_AVMusicEvent, 0},
    {&AVAUPresetEvent_c, &AVAUPresetEvent_m, "AVAUPresetEvent", "AVMusicEvent", P_AVAUPresetEvent, M_AVAUPresetEvent, 0},
    {&AVAudioEnvironmentDistanceAttenuationParameters_c, &AVAudioEnvironmentDistanceAttenuationParameters_m, "AVAudioEnvironmentDistanceAttenuationParameters", "NSObject", P_AVAudioEnvironmentDistanceAttenuationParameters, M_AVAudioEnvironmentDistanceAttenuationParameters, 0},
    {&AVAudioEnvironmentNode_c, &AVAudioEnvironmentNode_m, "AVAudioEnvironmentNode", "AVAudioNode", P_AVAudioEnvironmentNode, M_AVAudioEnvironmentNode, 0},
    {&AVAudioEnvironmentReverbParameters_c, &AVAudioEnvironmentReverbParameters_m, "AVAudioEnvironmentReverbParameters", "NSObject", P_AVAudioEnvironmentReverbParameters, M_AVAudioEnvironmentReverbParameters, 0},
    {&AVAudioMixingDestination_c, &AVAudioMixingDestination_m, "AVAudioMixingDestination", "NSObject", P_AVAudioMixingDestination, M_AVAudioMixingDestination, 0},
    {&AVAudioRoutingArbiter_c, &AVAudioRoutingArbiter_m, "AVAudioRoutingArbiter", "NSObject", P_AVAudioRoutingArbiter, M_AVAudioRoutingArbiter, 0},
    {&AVAudioSequencer_c, &AVAudioSequencer_m, "AVAudioSequencer", "NSObject", P_AVAudioSequencer, M_AVAudioSequencer, 0},
    {&AVAudioSessionCapability_c, &AVAudioSessionCapability_m, "AVAudioSessionCapability", "NSObject", P_AVAudioSessionCapability, M_AVAudioSessionCapability, 0},
    {&AVAudioSessionChannelDescription_c, &AVAudioSessionChannelDescription_m, "AVAudioSessionChannelDescription", "NSObject", P_AVAudioSessionChannelDescription, M_AVAudioSessionChannelDescription, 0},
    {&AVAudioSessionDataSourceDescription_c, &AVAudioSessionDataSourceDescription_m, "AVAudioSessionDataSourceDescription", "NSObject", P_AVAudioSessionDataSourceDescription, M_AVAudioSessionDataSourceDescription, 0},
    {&AVAudioSessionDeactivationContext_c, &AVAudioSessionDeactivationContext_m, "AVAudioSessionDeactivationContext", "NSObject", P_AVAudioSessionDeactivationContext, M_AVAudioSessionDeactivationContext, 0},
    {&AVAudioSessionInterruptionContext_c, &AVAudioSessionInterruptionContext_m, "AVAudioSessionInterruptionContext", "NSObject", P_AVAudioSessionInterruptionContext, M_AVAudioSessionInterruptionContext, 0},
    {&AVAudioSessionPortExtensionBluetoothMicrophone_c, &AVAudioSessionPortExtensionBluetoothMicrophone_m, "AVAudioSessionPortExtensionBluetoothMicrophone", "NSObject", P_AVAudioSessionPortExtensionBluetoothMicrophone, M_AVAudioSessionPortExtensionBluetoothMicrophone, 0},
    {&AVAudioSessionResumptionContext_c, &AVAudioSessionResumptionContext_m, "AVAudioSessionResumptionContext", "NSObject", P_AVAudioSessionResumptionContext, M_AVAudioSessionResumptionContext, 0},
    {&AVAudioUnitComponent_c, &AVAudioUnitComponent_m, "AVAudioUnitComponent", "NSObject", P_AVAudioUnitComponent, M_AVAudioUnitComponent, 0},
    {&AVAudioUnitComponentManager_c, &AVAudioUnitComponentManager_m, "AVAudioUnitComponentManager", "NSObject", P_AVAudioUnitComponentManager, M_AVAudioUnitComponentManager, 0},
    {&AVAudioUnitEQFilterParameters_c, &AVAudioUnitEQFilterParameters_m, "AVAudioUnitEQFilterParameters", "NSObject", P_AVAudioUnitEQFilterParameters, M_AVAudioUnitEQFilterParameters, 0},
    {&AVAudioUnitGenerator_c, &AVAudioUnitGenerator_m, "AVAudioUnitGenerator", "AVAudioUnit", P_AVAudioUnitGenerator, M_AVAudioUnitGenerator, 0},
    {&AVAudioUnitMIDIInstrument_c, &AVAudioUnitMIDIInstrument_m, "AVAudioUnitMIDIInstrument", "AVAudioUnit", P_AVAudioUnitMIDIInstrument, M_AVAudioUnitMIDIInstrument, 0},
    {&AVAudioUnitSampler_c, &AVAudioUnitSampler_m, "AVAudioUnitSampler", "AVAudioUnitMIDIInstrument", P_AVAudioUnitSampler, M_AVAudioUnitSampler, 0},
    {&AVExtendedNoteOnEvent_c, &AVExtendedNoteOnEvent_m, "AVExtendedNoteOnEvent", "AVMusicEvent", P_AVExtendedNoteOnEvent, M_AVExtendedNoteOnEvent, 0},
    {&AVExtendedTempoEvent_c, &AVExtendedTempoEvent_m, "AVExtendedTempoEvent", "AVMusicEvent", P_AVExtendedTempoEvent, M_AVExtendedTempoEvent, 0},
    {&AVMIDIChannelEvent_c, &AVMIDIChannelEvent_m, "AVMIDIChannelEvent", "AVMusicEvent", P_AVMIDIChannelEvent, M_AVMIDIChannelEvent, 0},
    {&AVMIDIChannelPressureEvent_c, &AVMIDIChannelPressureEvent_m, "AVMIDIChannelPressureEvent", "AVMIDIChannelEvent", P_AVMIDIChannelPressureEvent, M_AVMIDIChannelPressureEvent, 0},
    {&AVMIDIControlChangeEvent_c, &AVMIDIControlChangeEvent_m, "AVMIDIControlChangeEvent", "AVMIDIChannelEvent", P_AVMIDIControlChangeEvent, M_AVMIDIControlChangeEvent, 0},
    {&AVMIDIMetaEvent_c, &AVMIDIMetaEvent_m, "AVMIDIMetaEvent", "AVMusicEvent", P_AVMIDIMetaEvent, M_AVMIDIMetaEvent, 0},
    {&AVMIDINoteEvent_c, &AVMIDINoteEvent_m, "AVMIDINoteEvent", "AVMusicEvent", P_AVMIDINoteEvent, M_AVMIDINoteEvent, 0},
    {&AVMIDIPitchBendEvent_c, &AVMIDIPitchBendEvent_m, "AVMIDIPitchBendEvent", "AVMIDIChannelEvent", P_AVMIDIPitchBendEvent, M_AVMIDIPitchBendEvent, 0},
    {&AVMIDIPlayer_c, &AVMIDIPlayer_m, "AVMIDIPlayer", "NSObject", P_AVMIDIPlayer, M_AVMIDIPlayer, 0},
    {&AVMIDIPolyPressureEvent_c, &AVMIDIPolyPressureEvent_m, "AVMIDIPolyPressureEvent", "AVMIDIChannelEvent", P_AVMIDIPolyPressureEvent, M_AVMIDIPolyPressureEvent, 0},
    {&AVMIDIProgramChangeEvent_c, &AVMIDIProgramChangeEvent_m, "AVMIDIProgramChangeEvent", "AVMIDIChannelEvent", P_AVMIDIProgramChangeEvent, M_AVMIDIProgramChangeEvent, 0},
    {&AVMIDISysexEvent_c, &AVMIDISysexEvent_m, "AVMIDISysexEvent", "AVMusicEvent", P_AVMIDISysexEvent, M_AVMIDISysexEvent, 0},
    {&AVMusicTrack_c, &AVMusicTrack_m, "AVMusicTrack", "NSObject", P_AVMusicTrack, M_AVMusicTrack, 0},
    {&AVMusicUserEvent_c, &AVMusicUserEvent_m, "AVMusicUserEvent", "AVMusicEvent", P_AVMusicUserEvent, M_AVMusicUserEvent, 0},
    {&AVParameterEvent_c, &AVParameterEvent_m, "AVParameterEvent", "AVMusicEvent", P_AVParameterEvent, M_AVParameterEvent, 0},
    {&AVSpeechSynthesisMarker_c, &AVSpeechSynthesisMarker_m, "AVSpeechSynthesisMarker", "NSObject", P_AVSpeechSynthesisMarker, M_AVSpeechSynthesisMarker, 0},
    {&AVSpeechSynthesisProviderAudioUnit_c, &AVSpeechSynthesisProviderAudioUnit_m, "AVSpeechSynthesisProviderAudioUnit", "AUAudioUnit", P_AVSpeechSynthesisProviderAudioUnit, M_AVSpeechSynthesisProviderAudioUnit, 0},
    {&AVSpeechSynthesisProviderRequest_c, &AVSpeechSynthesisProviderRequest_m, "AVSpeechSynthesisProviderRequest", "NSObject", P_AVSpeechSynthesisProviderRequest, M_AVSpeechSynthesisProviderRequest, 0},
    {&AVSpeechSynthesisProviderVoice_c, &AVSpeechSynthesisProviderVoice_m, "AVSpeechSynthesisProviderVoice", "NSObject", P_AVSpeechSynthesisProviderVoice, M_AVSpeechSynthesisProviderVoice, 0},
    {&AXBrailleMap_c, &AXBrailleMap_m, "AXBrailleMap", "NSObject", P_AXBrailleMap, M_AXBrailleMap, 0},
    {&AXBrailleTable_c, &AXBrailleTable_m, "AXBrailleTable", "NSObject", P_AXBrailleTable, M_AXBrailleTable, 0},
    {&AXBrailleTranslationResult_c, &AXBrailleTranslationResult_m, "AXBrailleTranslationResult", "NSObject", P_AXBrailleTranslationResult, M_AXBrailleTranslationResult, 0},
    {&AXBrailleTranslator_c, &AXBrailleTranslator_m, "AXBrailleTranslator", "NSObject", P_AXBrailleTranslator, M_AXBrailleTranslator, 0},
    {&AXCategoricalDataAxisDescriptor_c, &AXCategoricalDataAxisDescriptor_m, "AXCategoricalDataAxisDescriptor", "NSObject", P_AXCategoricalDataAxisDescriptor, M_AXCategoricalDataAxisDescriptor, 0},
    {&AXChartDescriptor_c, &AXChartDescriptor_m, "AXChartDescriptor", "NSObject", P_AXChartDescriptor, M_AXChartDescriptor, 0},
    {&AXDataPoint_c, &AXDataPoint_m, "AXDataPoint", "NSObject", P_AXDataPoint, M_AXDataPoint, 0},
    {&AXDataPointValue_c, &AXDataPointValue_m, "AXDataPointValue", "NSObject", P_AXDataPointValue, M_AXDataPointValue, 0},
    {&AXDataSeriesDescriptor_c, &AXDataSeriesDescriptor_m, "AXDataSeriesDescriptor", "NSObject", P_AXDataSeriesDescriptor, M_AXDataSeriesDescriptor, 0},
    {&AXLiveAudioGraph_c, &AXLiveAudioGraph_m, "AXLiveAudioGraph", "NSObject", P_AXLiveAudioGraph, M_AXLiveAudioGraph, 0},
    {&AXMathExpression_c, &AXMathExpression_m, "AXMathExpression", "NSObject", P_AXMathExpression, M_AXMathExpression, 0},
    {&AXMathExpressionFenced_c, &AXMathExpressionFenced_m, "AXMathExpressionFenced", "AXMathExpression", P_AXMathExpressionFenced, M_AXMathExpressionFenced, 0},
    {&AXMathExpressionFraction_c, &AXMathExpressionFraction_m, "AXMathExpressionFraction", "AXMathExpression", P_AXMathExpressionFraction, M_AXMathExpressionFraction, 0},
    {&AXMathExpressionIdentifier_c, &AXMathExpressionIdentifier_m, "AXMathExpressionIdentifier", "AXMathExpression", P_AXMathExpressionIdentifier, M_AXMathExpressionIdentifier, 0},
    {&AXMathExpressionMultiscript_c, &AXMathExpressionMultiscript_m, "AXMathExpressionMultiscript", "AXMathExpression", P_AXMathExpressionMultiscript, M_AXMathExpressionMultiscript, 0},
    {&AXMathExpressionNumber_c, &AXMathExpressionNumber_m, "AXMathExpressionNumber", "AXMathExpression", P_AXMathExpressionNumber, M_AXMathExpressionNumber, 0},
    {&AXMathExpressionOperator_c, &AXMathExpressionOperator_m, "AXMathExpressionOperator", "AXMathExpression", P_AXMathExpressionOperator, M_AXMathExpressionOperator, 0},
    {&AXMathExpressionRoot_c, &AXMathExpressionRoot_m, "AXMathExpressionRoot", "AXMathExpression", P_AXMathExpressionRoot, M_AXMathExpressionRoot, 0},
    {&AXMathExpressionRow_c, &AXMathExpressionRow_m, "AXMathExpressionRow", "AXMathExpression", P_AXMathExpressionRow, M_AXMathExpressionRow, 0},
    {&AXMathExpressionSubSuperscript_c, &AXMathExpressionSubSuperscript_m, "AXMathExpressionSubSuperscript", "AXMathExpression", P_AXMathExpressionSubSuperscript, M_AXMathExpressionSubSuperscript, 0},
    {&AXMathExpressionTable_c, &AXMathExpressionTable_m, "AXMathExpressionTable", "AXMathExpression", P_AXMathExpressionTable, M_AXMathExpressionTable, 0},
    {&AXMathExpressionTableCell_c, &AXMathExpressionTableCell_m, "AXMathExpressionTableCell", "AXMathExpression", P_AXMathExpressionTableCell, M_AXMathExpressionTableCell, 0},
    {&AXMathExpressionTableRow_c, &AXMathExpressionTableRow_m, "AXMathExpressionTableRow", "AXMathExpression", P_AXMathExpressionTableRow, M_AXMathExpressionTableRow, 0},
    {&AXMathExpressionText_c, &AXMathExpressionText_m, "AXMathExpressionText", "AXMathExpression", P_AXMathExpressionText, M_AXMathExpressionText, 0},
    {&AXMathExpressionUnderOver_c, &AXMathExpressionUnderOver_m, "AXMathExpressionUnderOver", "AXMathExpression", P_AXMathExpressionUnderOver, M_AXMathExpressionUnderOver, 0},
    {&AXNumericDataAxisDescriptor_c, &AXNumericDataAxisDescriptor_m, "AXNumericDataAxisDescriptor", "NSObject", P_AXNumericDataAxisDescriptor, M_AXNumericDataAxisDescriptor, 0},
    {&AXRequest_c, &AXRequest_m, "AXRequest", "NSObject", P_AXRequest, M_AXRequest, 0},
    {&ACAccount_c, &ACAccount_m, "ACAccount", "NSObject", P_ACAccount, M_ACAccount, 0},
    {&ACAccountCredential_c, &ACAccountCredential_m, "ACAccountCredential", "NSObject", P_ACAccountCredential, M_ACAccountCredential, 0},
    {&ACAccountStore_c, &ACAccountStore_m, "ACAccountStore", "NSObject", P_ACAccountStore, M_ACAccountStore, 0},
    {&ACAccountType_c, &ACAccountType_m, "ACAccountType", "NSObject", P_ACAccountType, M_ACAccountType, 0},
    {&ATTrackingManager_c, &ATTrackingManager_m, "ATTrackingManager", "NSObject", P_ATTrackingManager, M_ATTrackingManager, 0},
    {&ASKPluginObject_c, &ASKPluginObject_m, "ASKPluginObject", "NSObject", P_ASKPluginObject, M_ASKPluginObject, 0},
    {&AVB1722ControlInterface_c, &AVB1722ControlInterface_m, "AVB1722ControlInterface", "NSObject", P_AVB1722ControlInterface, M_AVB1722ControlInterface, 0},
    {&AVB17221ACMPInterface_c, &AVB17221ACMPInterface_m, "AVB17221ACMPInterface", "AVB1722ControlInterface", P_AVB17221ACMPInterface, M_AVB17221ACMPInterface, 0},
    {&AVB17221ACMPMessage_c, &AVB17221ACMPMessage_m, "AVB17221ACMPMessage", "NSObject", P_AVB17221ACMPMessage, M_AVB17221ACMPMessage, 0},
    {&AVB17221AECPMessage_c, &AVB17221AECPMessage_m, "AVB17221AECPMessage", "NSObject", P_AVB17221AECPMessage, M_AVB17221AECPMessage, 0},
    {&AVB17221AECPAEMMessage_c, &AVB17221AECPAEMMessage_m, "AVB17221AECPAEMMessage", "AVB17221AECPMessage", P_AVB17221AECPAEMMessage, M_AVB17221AECPAEMMessage, 0},
    {&AVB17221AECPAVCMessage_c, &AVB17221AECPAVCMessage_m, "AVB17221AECPAVCMessage", "AVB17221AECPMessage", P_AVB17221AECPAVCMessage, M_AVB17221AECPAVCMessage, 0},
    {&AVB17221AECPAddressAccessMessage_c, &AVB17221AECPAddressAccessMessage_m, "AVB17221AECPAddressAccessMessage", "AVB17221AECPMessage", P_AVB17221AECPAddressAccessMessage, M_AVB17221AECPAddressAccessMessage, 0},
    {&AVB17221AECPAddressAccessTLV_c, &AVB17221AECPAddressAccessTLV_m, "AVB17221AECPAddressAccessTLV", "NSObject", P_AVB17221AECPAddressAccessTLV, M_AVB17221AECPAddressAccessTLV, 0},
    {&AVB17221AECPInterface_c, &AVB17221AECPInterface_m, "AVB17221AECPInterface", "AVB1722ControlInterface", P_AVB17221AECPInterface, M_AVB17221AECPInterface, 0},
    {&AVB17221AECPVendorMessage_c, &AVB17221AECPVendorMessage_m, "AVB17221AECPVendorMessage", "AVB17221AECPMessage", P_AVB17221AECPVendorMessage, M_AVB17221AECPVendorMessage, 0},
    {&AVB17221Entity_c, &AVB17221Entity_m, "AVB17221Entity", "NSObject", P_AVB17221Entity, M_AVB17221Entity, 0},
    {&AVB17221EntityDiscovery_c, &AVB17221EntityDiscovery_m, "AVB17221EntityDiscovery", "NSObject", P_AVB17221EntityDiscovery, M_AVB17221EntityDiscovery, 0},
    {&AVBCentralManager_c, &AVBCentralManager_m, "AVBCentralManager", "NSObject", P_AVBCentralManager, M_AVBCentralManager, 0},
    {&AVBInterface_c, &AVBInterface_m, "AVBInterface", "NSObject", P_AVBInterface, M_AVBInterface, 0},
    {&AVBEthernetInterface_c, &AVBEthernetInterface_m, "AVBEthernetInterface", "AVBInterface", P_AVBEthernetInterface, M_AVBEthernetInterface, 0},
    {&AVBIPAddress_c, &AVBIPAddress_m, "AVBIPAddress", "NSObject", P_AVBIPAddress, M_AVBIPAddress, 0},
    {&AVBMACAddress_c, &AVBMACAddress_m, "AVBMACAddress", "NSObject", P_AVBMACAddress, M_AVBMACAddress, 0},
    {&BAAppExtensionInfo_c, &BAAppExtensionInfo_m, "BAAppExtensionInfo", "NSObject", P_BAAppExtensionInfo, M_BAAppExtensionInfo, 0},
    {&BAAssetPack_c, &BAAssetPack_m, "BAAssetPack", "NSObject", P_BAAssetPack, M_BAAssetPack, 0},
    {&BAAssetPackManager_c, &BAAssetPackManager_m, "BAAssetPackManager", "NSObject", P_BAAssetPackManager, M_BAAssetPackManager, 0},
    {&BAAssetPackManifest_c, &BAAssetPackManifest_m, "BAAssetPackManifest", "NSObject", P_BAAssetPackManifest, M_BAAssetPackManifest, 0},
    {&BADownload_c, &BADownload_m, "BADownload", "NSObject", P_BADownload, M_BADownload, 0},
    {&BADownloadManager_c, &BADownloadManager_m, "BADownloadManager", "NSObject", P_BADownloadManager, M_BADownloadManager, 0},
    {&BAURLDownload_c, &BAURLDownload_m, "BAURLDownload", "BADownload", P_BAURLDownload, M_BAURLDownload, 0},
    {&BEAccessibilityTextMarker_c, &BEAccessibilityTextMarker_m, "BEAccessibilityTextMarker", "NSObject", P_BEAccessibilityTextMarker, M_BEAccessibilityTextMarker, 0},
    {&BEAccessibilityTextMarkerRange_c, &BEAccessibilityTextMarkerRange_m, "BEAccessibilityTextMarkerRange", "NSObject", P_BEAccessibilityTextMarkerRange, M_BEAccessibilityTextMarkerRange, 0},
    {&BEDownloadMonitor_c, &BEDownloadMonitor_m, "BEDownloadMonitor", "NSObject", P_BEDownloadMonitor, M_BEDownloadMonitor, 0},
    {&BEDownloadMonitorLocation_c, &BEDownloadMonitorLocation_m, "BEDownloadMonitorLocation", "NSObject", P_BEDownloadMonitorLocation, M_BEDownloadMonitorLocation, 0},
    {&BENetworkingProcess_c, &BENetworkingProcess_m, "BENetworkingProcess", "NSObject", P_BENetworkingProcess, M_BENetworkingProcess, 0},
    {&BEProcessCapability_c, &BEProcessCapability_m, "BEProcessCapability", "NSObject", P_BEProcessCapability, M_BEProcessCapability, 0},
    {&BERenderingProcess_c, &BERenderingProcess_m, "BERenderingProcess", "NSObject", P_BERenderingProcess, M_BERenderingProcess, 0},
    {&BETextAlternatives_c, &BETextAlternatives_m, "BETextAlternatives", "NSObject", P_BETextAlternatives, M_BETextAlternatives, 0},
    {&BETextSuggestion_c, &BETextSuggestion_m, "BETextSuggestion", "NSObject", P_BETextSuggestion, M_BETextSuggestion, 0},
    {&BEWebAppManifest_c, &BEWebAppManifest_m, "BEWebAppManifest", "NSObject", P_BEWebAppManifest, M_BEWebAppManifest, 0},
    {&BEWebContentProcess_c, &BEWebContentProcess_m, "BEWebContentProcess", "NSObject", P_BEWebContentProcess, M_BEWebContentProcess, 0},
    {&CXAction_c, &CXAction_m, "CXAction", "NSObject", P_CXAction, M_CXAction, 0},
    {&CXCallAction_c, &CXCallAction_m, "CXCallAction", "CXAction", P_CXCallAction, M_CXCallAction, 0},
    {&CXCallDirectoryExtensionContext_c, &CXCallDirectoryExtensionContext_m, "CXCallDirectoryExtensionContext", "NSExtensionContext", P_CXCallDirectoryExtensionContext, M_CXCallDirectoryExtensionContext, 0},
    {&CXCallDirectoryManager_c, &CXCallDirectoryManager_m, "CXCallDirectoryManager", "NSObject", P_CXCallDirectoryManager, M_CXCallDirectoryManager, 0},
    {&CXCallDirectoryProvider_c, &CXCallDirectoryProvider_m, "CXCallDirectoryProvider", "NSObject", P_CXCallDirectoryProvider, M_CXCallDirectoryProvider, 0},
    {&CXPlayDTMFCallAction_c, &CXPlayDTMFCallAction_m, "CXPlayDTMFCallAction", "CXCallAction", P_CXPlayDTMFCallAction, M_CXPlayDTMFCallAction, 0},
    {&CXSetGroupCallAction_c, &CXSetGroupCallAction_m, "CXSetGroupCallAction", "CXCallAction", P_CXSetGroupCallAction, M_CXSetGroupCallAction, 0},
    {&CNAssetInfo_c, &CNAssetInfo_m, "CNAssetInfo", "NSObject", P_CNAssetInfo, M_CNAssetInfo, 0},
    {&CNAssetPreprocessConfiguration_c, &CNAssetPreprocessConfiguration_m, "CNAssetPreprocessConfiguration", "NSObject", P_CNAssetPreprocessConfiguration, M_CNAssetPreprocessConfiguration, 0},
    {&CNAssetSpatialAudioInfo_c, &CNAssetSpatialAudioInfo_m, "CNAssetSpatialAudioInfo", "NSObject", P_CNAssetSpatialAudioInfo, M_CNAssetSpatialAudioInfo, 0},
    {&CNBoundsPrediction_c, &CNBoundsPrediction_m, "CNBoundsPrediction", "NSObject", P_CNBoundsPrediction, M_CNBoundsPrediction, 0},
    {&CNCompositionInfo_c, &CNCompositionInfo_m, "CNCompositionInfo", "CNAssetInfo", P_CNCompositionInfo, M_CNCompositionInfo, 0},
    {&CNDetectionTrack_c, &CNDetectionTrack_m, "CNDetectionTrack", "NSObject", P_CNDetectionTrack, M_CNDetectionTrack, 0},
    {&CNCustomDetectionTrack_c, &CNCustomDetectionTrack_m, "CNCustomDetectionTrack", "CNDetectionTrack", P_CNCustomDetectionTrack, M_CNCustomDetectionTrack, 0},
    {&CNDecision_c, &CNDecision_m, "CNDecision", "NSObject", P_CNDecision, M_CNDecision, 0},
    {&CNDetection_c, &CNDetection_m, "CNDetection", "NSObject", P_CNDetection, M_CNDetection, 0},
    {&CNFixedDetectionTrack_c, &CNFixedDetectionTrack_m, "CNFixedDetectionTrack", "CNDetectionTrack", P_CNFixedDetectionTrack, M_CNFixedDetectionTrack, 0},
    {&CNImageRenderingSession_c, &CNImageRenderingSession_m, "CNImageRenderingSession", "NSObject", P_CNImageRenderingSession, M_CNImageRenderingSession, 0},
    {&CNImageRenderingSessionConfiguration_c, &CNImageRenderingSessionConfiguration_m, "CNImageRenderingSessionConfiguration", "NSObject", P_CNImageRenderingSessionConfiguration, M_CNImageRenderingSessionConfiguration, 0},
    {&CNObjectTracker_c, &CNObjectTracker_m, "CNObjectTracker", "NSObject", P_CNObjectTracker, M_CNObjectTracker, 0},
    {&CNRenderingSession_c, &CNRenderingSession_m, "CNRenderingSession", "NSObject", P_CNRenderingSession, M_CNRenderingSession, 0},
    {&CNRenderingSessionAttributes_c, &CNRenderingSessionAttributes_m, "CNRenderingSessionAttributes", "NSObject", P_CNRenderingSessionAttributes, M_CNRenderingSessionAttributes, 0},
    {&CNRenderingSessionFrameAttributes_c, &CNRenderingSessionFrameAttributes_m, "CNRenderingSessionFrameAttributes", "NSObject", P_CNRenderingSessionFrameAttributes, M_CNRenderingSessionFrameAttributes, 0},
    {&CNScript_c, &CNScript_m, "CNScript", "NSObject", P_CNScript, M_CNScript, 0},
    {&CNScriptChanges_c, &CNScriptChanges_m, "CNScriptChanges", "NSObject", P_CNScriptChanges, M_CNScriptChanges, 0},
    {&CNScriptFrame_c, &CNScriptFrame_m, "CNScriptFrame", "NSObject", P_CNScriptFrame, M_CNScriptFrame, 0},
    {&CKAllowedSharingOptions_c, &CKAllowedSharingOptions_m, "CKAllowedSharingOptions", "NSObject", P_CKAllowedSharingOptions, M_CKAllowedSharingOptions, 0},
    {&CKDatabaseNotification_c, &CKDatabaseNotification_m, "CKDatabaseNotification", "CKNotification", P_CKDatabaseNotification, M_CKDatabaseNotification, 0},
    {&CKFetchNotificationChangesOperation_c, &CKFetchNotificationChangesOperation_m, "CKFetchNotificationChangesOperation", "CKOperation", P_CKFetchNotificationChangesOperation, M_CKFetchNotificationChangesOperation, 0},
    {&CKFetchRecordZoneChangesOptions_c, &CKFetchRecordZoneChangesOptions_m, "CKFetchRecordZoneChangesOptions", "NSObject", P_CKFetchRecordZoneChangesOptions, M_CKFetchRecordZoneChangesOptions, 0},
    {&CKLocationSortDescriptor_c, &CKLocationSortDescriptor_m, "CKLocationSortDescriptor", "NSSortDescriptor", P_CKLocationSortDescriptor, M_CKLocationSortDescriptor, 0},
    {&CKMarkNotificationsReadOperation_c, &CKMarkNotificationsReadOperation_m, "CKMarkNotificationsReadOperation", "CKOperation", P_CKMarkNotificationsReadOperation, M_CKMarkNotificationsReadOperation, 0},
    {&CKModifyBadgeOperation_c, &CKModifyBadgeOperation_m, "CKModifyBadgeOperation", "CKOperation", P_CKModifyBadgeOperation, M_CKModifyBadgeOperation, 0},
    {&CKNotificationID_c, &CKNotificationID_m, "CKNotificationID", "NSObject", P_CKNotificationID, M_CKNotificationID, 0},
    {&CKQueryNotification_c, &CKQueryNotification_m, "CKQueryNotification", "CKNotification", P_CKQueryNotification, M_CKQueryNotification, 0},
    {&CKRecordZoneNotification_c, &CKRecordZoneNotification_m, "CKRecordZoneNotification", "CKNotification", P_CKRecordZoneNotification, M_CKRecordZoneNotification, 0},
    {&CKShareAccessRequester_c, &CKShareAccessRequester_m, "CKShareAccessRequester", "NSObject", P_CKShareAccessRequester, M_CKShareAccessRequester, 0},
    {&CKShareBlockedIdentity_c, &CKShareBlockedIdentity_m, "CKShareBlockedIdentity", "NSObject", P_CKShareBlockedIdentity, M_CKShareBlockedIdentity, 0},
    {&CKShareRequestAccessOperation_c, &CKShareRequestAccessOperation_m, "CKShareRequestAccessOperation", "CKOperation", P_CKShareRequestAccessOperation, M_CKShareRequestAccessOperation, 0},
    {&CKSyncEngine_c, &CKSyncEngine_m, "CKSyncEngine", "NSObject", P_CKSyncEngine, M_CKSyncEngine, 0},
    {&CKSyncEngineEvent_c, &CKSyncEngineEvent_m, "CKSyncEngineEvent", "NSObject", P_CKSyncEngineEvent, M_CKSyncEngineEvent, 0},
    {&CKSyncEngineAccountChangeEvent_c, &CKSyncEngineAccountChangeEvent_m, "CKSyncEngineAccountChangeEvent", "CKSyncEngineEvent", P_CKSyncEngineAccountChangeEvent, M_CKSyncEngineAccountChangeEvent, 0},
    {&CKSyncEngineConfiguration_c, &CKSyncEngineConfiguration_m, "CKSyncEngineConfiguration", "NSObject", P_CKSyncEngineConfiguration, M_CKSyncEngineConfiguration, 0},
    {&CKSyncEngineDidFetchChangesEvent_c, &CKSyncEngineDidFetchChangesEvent_m, "CKSyncEngineDidFetchChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineDidFetchChangesEvent, M_CKSyncEngineDidFetchChangesEvent, 0},
    {&CKSyncEngineDidFetchRecordZoneChangesEvent_c, &CKSyncEngineDidFetchRecordZoneChangesEvent_m, "CKSyncEngineDidFetchRecordZoneChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineDidFetchRecordZoneChangesEvent, M_CKSyncEngineDidFetchRecordZoneChangesEvent, 0},
    {&CKSyncEngineDidSendChangesEvent_c, &CKSyncEngineDidSendChangesEvent_m, "CKSyncEngineDidSendChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineDidSendChangesEvent, M_CKSyncEngineDidSendChangesEvent, 0},
    {&CKSyncEngineFailedRecordSave_c, &CKSyncEngineFailedRecordSave_m, "CKSyncEngineFailedRecordSave", "NSObject", P_CKSyncEngineFailedRecordSave, M_CKSyncEngineFailedRecordSave, 0},
    {&CKSyncEngineFailedZoneSave_c, &CKSyncEngineFailedZoneSave_m, "CKSyncEngineFailedZoneSave", "NSObject", P_CKSyncEngineFailedZoneSave, M_CKSyncEngineFailedZoneSave, 0},
    {&CKSyncEngineFetchChangesContext_c, &CKSyncEngineFetchChangesContext_m, "CKSyncEngineFetchChangesContext", "NSObject", P_CKSyncEngineFetchChangesContext, M_CKSyncEngineFetchChangesContext, 0},
    {&CKSyncEngineFetchChangesOptions_c, &CKSyncEngineFetchChangesOptions_m, "CKSyncEngineFetchChangesOptions", "NSObject", P_CKSyncEngineFetchChangesOptions, M_CKSyncEngineFetchChangesOptions, 0},
    {&CKSyncEngineFetchChangesScope_c, &CKSyncEngineFetchChangesScope_m, "CKSyncEngineFetchChangesScope", "NSObject", P_CKSyncEngineFetchChangesScope, M_CKSyncEngineFetchChangesScope, 0},
    {&CKSyncEngineFetchedDatabaseChangesEvent_c, &CKSyncEngineFetchedDatabaseChangesEvent_m, "CKSyncEngineFetchedDatabaseChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineFetchedDatabaseChangesEvent, M_CKSyncEngineFetchedDatabaseChangesEvent, 0},
    {&CKSyncEngineFetchedRecordDeletion_c, &CKSyncEngineFetchedRecordDeletion_m, "CKSyncEngineFetchedRecordDeletion", "NSObject", P_CKSyncEngineFetchedRecordDeletion, M_CKSyncEngineFetchedRecordDeletion, 0},
    {&CKSyncEngineFetchedRecordZoneChangesEvent_c, &CKSyncEngineFetchedRecordZoneChangesEvent_m, "CKSyncEngineFetchedRecordZoneChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineFetchedRecordZoneChangesEvent, M_CKSyncEngineFetchedRecordZoneChangesEvent, 0},
    {&CKSyncEngineFetchedZoneDeletion_c, &CKSyncEngineFetchedZoneDeletion_m, "CKSyncEngineFetchedZoneDeletion", "NSObject", P_CKSyncEngineFetchedZoneDeletion, M_CKSyncEngineFetchedZoneDeletion, 0},
    {&CKSyncEnginePendingDatabaseChange_c, &CKSyncEnginePendingDatabaseChange_m, "CKSyncEnginePendingDatabaseChange", "NSObject", P_CKSyncEnginePendingDatabaseChange, M_CKSyncEnginePendingDatabaseChange, 0},
    {&CKSyncEnginePendingRecordZoneChange_c, &CKSyncEnginePendingRecordZoneChange_m, "CKSyncEnginePendingRecordZoneChange", "NSObject", P_CKSyncEnginePendingRecordZoneChange, M_CKSyncEnginePendingRecordZoneChange, 0},
    {&CKSyncEnginePendingZoneDelete_c, &CKSyncEnginePendingZoneDelete_m, "CKSyncEnginePendingZoneDelete", "CKSyncEnginePendingDatabaseChange", P_CKSyncEnginePendingZoneDelete, M_CKSyncEnginePendingZoneDelete, 0},
    {&CKSyncEnginePendingZoneSave_c, &CKSyncEnginePendingZoneSave_m, "CKSyncEnginePendingZoneSave", "CKSyncEnginePendingDatabaseChange", P_CKSyncEnginePendingZoneSave, M_CKSyncEnginePendingZoneSave, 0},
    {&CKSyncEngineRecordZoneChangeBatch_c, &CKSyncEngineRecordZoneChangeBatch_m, "CKSyncEngineRecordZoneChangeBatch", "NSObject", P_CKSyncEngineRecordZoneChangeBatch, M_CKSyncEngineRecordZoneChangeBatch, 0},
    {&CKSyncEngineSendChangesContext_c, &CKSyncEngineSendChangesContext_m, "CKSyncEngineSendChangesContext", "NSObject", P_CKSyncEngineSendChangesContext, M_CKSyncEngineSendChangesContext, 0},
    {&CKSyncEngineSendChangesOptions_c, &CKSyncEngineSendChangesOptions_m, "CKSyncEngineSendChangesOptions", "NSObject", P_CKSyncEngineSendChangesOptions, M_CKSyncEngineSendChangesOptions, 0},
    {&CKSyncEngineSendChangesScope_c, &CKSyncEngineSendChangesScope_m, "CKSyncEngineSendChangesScope", "NSObject", P_CKSyncEngineSendChangesScope, M_CKSyncEngineSendChangesScope, 0},
    {&CKSyncEngineSentDatabaseChangesEvent_c, &CKSyncEngineSentDatabaseChangesEvent_m, "CKSyncEngineSentDatabaseChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineSentDatabaseChangesEvent, M_CKSyncEngineSentDatabaseChangesEvent, 0},
    {&CKSyncEngineSentRecordZoneChangesEvent_c, &CKSyncEngineSentRecordZoneChangesEvent_m, "CKSyncEngineSentRecordZoneChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineSentRecordZoneChangesEvent, M_CKSyncEngineSentRecordZoneChangesEvent, 0},
    {&CKSyncEngineState_c, &CKSyncEngineState_m, "CKSyncEngineState", "NSObject", P_CKSyncEngineState, M_CKSyncEngineState, 0},
    {&CKSyncEngineStateSerialization_c, &CKSyncEngineStateSerialization_m, "CKSyncEngineStateSerialization", "NSObject", P_CKSyncEngineStateSerialization, M_CKSyncEngineStateSerialization, 0},
    {&CKSyncEngineStateUpdateEvent_c, &CKSyncEngineStateUpdateEvent_m, "CKSyncEngineStateUpdateEvent", "CKSyncEngineEvent", P_CKSyncEngineStateUpdateEvent, M_CKSyncEngineStateUpdateEvent, 0},
    {&CKSyncEngineWillFetchChangesEvent_c, &CKSyncEngineWillFetchChangesEvent_m, "CKSyncEngineWillFetchChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineWillFetchChangesEvent, M_CKSyncEngineWillFetchChangesEvent, 0},
    {&CKSyncEngineWillFetchRecordZoneChangesEvent_c, &CKSyncEngineWillFetchRecordZoneChangesEvent_m, "CKSyncEngineWillFetchRecordZoneChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineWillFetchRecordZoneChangesEvent, M_CKSyncEngineWillFetchRecordZoneChangesEvent, 0},
    {&CKSyncEngineWillSendChangesEvent_c, &CKSyncEngineWillSendChangesEvent_m, "CKSyncEngineWillSendChangesEvent", "CKSyncEngineEvent", P_CKSyncEngineWillSendChangesEvent, M_CKSyncEngineWillSendChangesEvent, 0},
    {&CKSystemSharingUIObserver_c, &CKSystemSharingUIObserver_m, "CKSystemSharingUIObserver", "NSObject", P_CKSystemSharingUIObserver, M_CKSystemSharingUIObserver, 0},
    {&CBIdentityPicker_c, &CBIdentityPicker_m, "CBIdentityPicker", "NSObject", P_CBIdentityPicker, M_CBIdentityPicker, 0},
    {&CBL2CAPChannel_c, &CBL2CAPChannel_m, "CBL2CAPChannel", "NSObject", P_CBL2CAPChannel, M_CBL2CAPChannel, 0},
    {&CIBarcodeDescriptor_c, &CIBarcodeDescriptor_m, "CIBarcodeDescriptor", "NSObject", P_CIBarcodeDescriptor, M_CIBarcodeDescriptor, 0},
    {&CIAztecCodeDescriptor_c, &CIAztecCodeDescriptor_m, "CIAztecCodeDescriptor", "CIBarcodeDescriptor", P_CIAztecCodeDescriptor, M_CIAztecCodeDescriptor, 0},
    {&CIDataMatrixCodeDescriptor_c, &CIDataMatrixCodeDescriptor_m, "CIDataMatrixCodeDescriptor", "CIBarcodeDescriptor", P_CIDataMatrixCodeDescriptor, M_CIDataMatrixCodeDescriptor, 0},
    {&CIFilterGenerator_c, &CIFilterGenerator_m, "CIFilterGenerator", "NSObject", P_CIFilterGenerator, M_CIFilterGenerator, 0},
    {&CIFilterShape_c, &CIFilterShape_m, "CIFilterShape", "NSObject", P_CIFilterShape, M_CIFilterShape, 0},
    {&CIImageAccumulator_c, &CIImageAccumulator_m, "CIImageAccumulator", "NSObject", P_CIImageAccumulator, M_CIImageAccumulator, 0},
    {&CIPDF417CodeDescriptor_c, &CIPDF417CodeDescriptor_m, "CIPDF417CodeDescriptor", "CIBarcodeDescriptor", P_CIPDF417CodeDescriptor, M_CIPDF417CodeDescriptor, 0},
    {&CIPlugIn_c, &CIPlugIn_m, "CIPlugIn", "NSObject", P_CIPlugIn, M_CIPlugIn, 0},
    {&CIRAWFilter_c, &CIRAWFilter_m, "CIRAWFilter", "CIFilter", P_CIRAWFilter, M_CIRAWFilter, 0},
    {&CIRectangleFeature_c, &CIRectangleFeature_m, "CIRectangleFeature", "CIFeature", P_CIRectangleFeature, M_CIRectangleFeature, 0},
    {&CIRenderInfo_c, &CIRenderInfo_m, "CIRenderInfo", "NSObject", P_CIRenderInfo, M_CIRenderInfo, 0},
    {&CITextFeature_c, &CITextFeature_m, "CITextFeature", "CIFeature", P_CITextFeature, M_CITextFeature, 0},
    {&MIDI2DeviceInfo_c, &MIDI2DeviceInfo_m, "MIDI2DeviceInfo", "NSObject", P_MIDI2DeviceInfo, M_MIDI2DeviceInfo, 0},
    {&MIDICIDevice_c, &MIDICIDevice_m, "MIDICIDevice", "NSObject", P_MIDICIDevice, M_MIDICIDevice, 0},
    {&MIDICIDeviceInfo_c, &MIDICIDeviceInfo_m, "MIDICIDeviceInfo", "NSObject", P_MIDICIDeviceInfo, M_MIDICIDeviceInfo, 0},
    {&MIDICIDeviceManager_c, &MIDICIDeviceManager_m, "MIDICIDeviceManager", "NSObject", P_MIDICIDeviceManager, M_MIDICIDeviceManager, 0},
    {&MIDICIDiscoveredNode_c, &MIDICIDiscoveredNode_m, "MIDICIDiscoveredNode", "NSObject", P_MIDICIDiscoveredNode, M_MIDICIDiscoveredNode, 0},
    {&MIDICIDiscoveryManager_c, &MIDICIDiscoveryManager_m, "MIDICIDiscoveryManager", "NSObject", P_MIDICIDiscoveryManager, M_MIDICIDiscoveryManager, 0},
    {&MIDICIProfile_c, &MIDICIProfile_m, "MIDICIProfile", "NSObject", P_MIDICIProfile, M_MIDICIProfile, 0},
    {&MIDICIProfileState_c, &MIDICIProfileState_m, "MIDICIProfileState", "NSObject", P_MIDICIProfileState, M_MIDICIProfileState, 0},
    {&MIDICIResponder_c, &MIDICIResponder_m, "MIDICIResponder", "NSObject", P_MIDICIResponder, M_MIDICIResponder, 0},
    {&MIDICISession_c, &MIDICISession_m, "MIDICISession", "NSObject", P_MIDICISession, M_MIDICISession, 0},
    {&MIDINetworkConnection_c, &MIDINetworkConnection_m, "MIDINetworkConnection", "NSObject", P_MIDINetworkConnection, M_MIDINetworkConnection, 0},
    {&MIDINetworkHost_c, &MIDINetworkHost_m, "MIDINetworkHost", "NSObject", P_MIDINetworkHost, M_MIDINetworkHost, 0},
    {&MIDINetworkSession_c, &MIDINetworkSession_m, "MIDINetworkSession", "NSObject", P_MIDINetworkSession, M_MIDINetworkSession, 0},
    {&MIDIUMPCIProfile_c, &MIDIUMPCIProfile_m, "MIDIUMPCIProfile", "NSObject", P_MIDIUMPCIProfile, M_MIDIUMPCIProfile, 0},
    {&MIDIUMPEndpoint_c, &MIDIUMPEndpoint_m, "MIDIUMPEndpoint", "NSObject", P_MIDIUMPEndpoint, M_MIDIUMPEndpoint, 0},
    {&MIDIUMPEndpointManager_c, &MIDIUMPEndpointManager_m, "MIDIUMPEndpointManager", "NSObject", P_MIDIUMPEndpointManager, M_MIDIUMPEndpointManager, 0},
    {&MIDIUMPFunctionBlock_c, &MIDIUMPFunctionBlock_m, "MIDIUMPFunctionBlock", "NSObject", P_MIDIUMPFunctionBlock, M_MIDIUMPFunctionBlock, 0},
    {&MIDIUMPMutableEndpoint_c, &MIDIUMPMutableEndpoint_m, "MIDIUMPMutableEndpoint", "MIDIUMPEndpoint", P_MIDIUMPMutableEndpoint, M_MIDIUMPMutableEndpoint, 0},
    {&MIDIUMPMutableFunctionBlock_c, &MIDIUMPMutableFunctionBlock_m, "MIDIUMPMutableFunctionBlock", "MIDIUMPFunctionBlock", P_MIDIUMPMutableFunctionBlock, M_MIDIUMPMutableFunctionBlock, 0},
    {&CMIOExtensionClient_c, &CMIOExtensionClient_m, "CMIOExtensionClient", "NSObject", P_CMIOExtensionClient, M_CMIOExtensionClient, 0},
    {&CMIOExtensionPropertyAttributes_c, &CMIOExtensionPropertyAttributes_m, "CMIOExtensionPropertyAttributes", "NSObject", P_CMIOExtensionPropertyAttributes, M_CMIOExtensionPropertyAttributes, 0},
    {&CMIOExtensionPropertyState_c, &CMIOExtensionPropertyState_m, "CMIOExtensionPropertyState", "NSObject", P_CMIOExtensionPropertyState, M_CMIOExtensionPropertyState, 0},
    {&CMIOExtensionStreamCustomClockConfiguration_c, &CMIOExtensionStreamCustomClockConfiguration_m, "CMIOExtensionStreamCustomClockConfiguration", "NSObject", P_CMIOExtensionStreamCustomClockConfiguration, M_CMIOExtensionStreamCustomClockConfiguration, 0},
    {&CMLogItem_c, &CMLogItem_m, "CMLogItem", "NSObject", P_CMLogItem, M_CMLogItem, 0},
    {&CMAbsoluteAltitudeData_c, &CMAbsoluteAltitudeData_m, "CMAbsoluteAltitudeData", "CMLogItem", P_CMAbsoluteAltitudeData, M_CMAbsoluteAltitudeData, 0},
    {&CMAccelerometerData_c, &CMAccelerometerData_m, "CMAccelerometerData", "CMLogItem", P_CMAccelerometerData, M_CMAccelerometerData, 0},
    {&CMAltitudeData_c, &CMAltitudeData_m, "CMAltitudeData", "CMLogItem", P_CMAltitudeData, M_CMAltitudeData, 0},
    {&CMAmbientPressureData_c, &CMAmbientPressureData_m, "CMAmbientPressureData", "CMLogItem", P_CMAmbientPressureData, M_CMAmbientPressureData, 0},
    {&CMAttitude_c, &CMAttitude_m, "CMAttitude", "NSObject", P_CMAttitude, M_CMAttitude, 0},
    {&CMBatchedSensorManager_c, &CMBatchedSensorManager_m, "CMBatchedSensorManager", "NSObject", P_CMBatchedSensorManager, M_CMBatchedSensorManager, 0},
    {&CMDeviceMotion_c, &CMDeviceMotion_m, "CMDeviceMotion", "CMLogItem", P_CMDeviceMotion, M_CMDeviceMotion, 0},
    {&CMDyskineticSymptomResult_c, &CMDyskineticSymptomResult_m, "CMDyskineticSymptomResult", "NSObject", P_CMDyskineticSymptomResult, M_CMDyskineticSymptomResult, 0},
    {&CMGyroData_c, &CMGyroData_m, "CMGyroData", "CMLogItem", P_CMGyroData, M_CMGyroData, 0},
    {&CMHeadphoneActivityManager_c, &CMHeadphoneActivityManager_m, "CMHeadphoneActivityManager", "NSObject", P_CMHeadphoneActivityManager, M_CMHeadphoneActivityManager, 0},
    {&CMHeadphoneMotionManager_c, &CMHeadphoneMotionManager_m, "CMHeadphoneMotionManager", "NSObject", P_CMHeadphoneMotionManager, M_CMHeadphoneMotionManager, 0},
    {&CMHighFrequencyHeartRateData_c, &CMHighFrequencyHeartRateData_m, "CMHighFrequencyHeartRateData", "CMLogItem", P_CMHighFrequencyHeartRateData, M_CMHighFrequencyHeartRateData, 0},
    {&CMMagnetometerData_c, &CMMagnetometerData_m, "CMMagnetometerData", "CMLogItem", P_CMMagnetometerData, M_CMMagnetometerData, 0},
    {&CMMotionActivity_c, &CMMotionActivity_m, "CMMotionActivity", "CMLogItem", P_CMMotionActivity, M_CMMotionActivity, 0},
    {&CMMotionActivityManager_c, &CMMotionActivityManager_m, "CMMotionActivityManager", "NSObject", P_CMMotionActivityManager, M_CMMotionActivityManager, 0},
    {&CMOdometerData_c, &CMOdometerData_m, "CMOdometerData", "NSObject", P_CMOdometerData, M_CMOdometerData, 0},
    {&CMPedometer_c, &CMPedometer_m, "CMPedometer", "NSObject", P_CMPedometer, M_CMPedometer, 0},
    {&CMPedometerData_c, &CMPedometerData_m, "CMPedometerData", "NSObject", P_CMPedometerData, M_CMPedometerData, 0},
    {&CMPedometerEvent_c, &CMPedometerEvent_m, "CMPedometerEvent", "NSObject", P_CMPedometerEvent, M_CMPedometerEvent, 0},
    {&CMRecordedAccelerometerData_c, &CMRecordedAccelerometerData_m, "CMRecordedAccelerometerData", "CMAccelerometerData", P_CMRecordedAccelerometerData, M_CMRecordedAccelerometerData, 0},
    {&CMRecordedDeviceMotion_c, &CMRecordedDeviceMotion_m, "CMRecordedDeviceMotion", "CMDeviceMotion", P_CMRecordedDeviceMotion, M_CMRecordedDeviceMotion, 0},
    {&CMRecordedPressureData_c, &CMRecordedPressureData_m, "CMRecordedPressureData", "CMAmbientPressureData", P_CMRecordedPressureData, M_CMRecordedPressureData, 0},
    {&CMRotationRateData_c, &CMRotationRateData_m, "CMRotationRateData", "CMLogItem", P_CMRotationRateData, M_CMRotationRateData, 0},
    {&CMRecordedRotationRateData_c, &CMRecordedRotationRateData_m, "CMRecordedRotationRateData", "CMRotationRateData", P_CMRecordedRotationRateData, M_CMRecordedRotationRateData, 0},
    {&CMSensorDataList_c, &CMSensorDataList_m, "CMSensorDataList", "NSObject", P_CMSensorDataList, M_CMSensorDataList, 0},
    {&CMSensorRecorder_c, &CMSensorRecorder_m, "CMSensorRecorder", "NSObject", P_CMSensorRecorder, M_CMSensorRecorder, 0},
    {&CMStepCounter_c, &CMStepCounter_m, "CMStepCounter", "NSObject", P_CMStepCounter, M_CMStepCounter, 0},
    {&CMTremorResult_c, &CMTremorResult_m, "CMTremorResult", "NSObject", P_CMTremorResult, M_CMTremorResult, 0},
    {&TKTLVRecord_c, &TKTLVRecord_m, "TKTLVRecord", "NSObject", P_TKTLVRecord, M_TKTLVRecord, 0},
    {&TKBERTLVRecord_c, &TKBERTLVRecord_m, "TKBERTLVRecord", "TKTLVRecord", P_TKBERTLVRecord, M_TKBERTLVRecord, 0},
    {&TKCompactTLVRecord_c, &TKCompactTLVRecord_m, "TKCompactTLVRecord", "TKTLVRecord", P_TKCompactTLVRecord, M_TKCompactTLVRecord, 0},
    {&TKSimpleTLVRecord_c, &TKSimpleTLVRecord_m, "TKSimpleTLVRecord", "TKTLVRecord", P_TKSimpleTLVRecord, M_TKSimpleTLVRecord, 0},
    {&TKSmartCardATR_c, &TKSmartCardATR_m, "TKSmartCardATR", "NSObject", P_TKSmartCardATR, M_TKSmartCardATR, 0},
    {&TKSmartCardATRInterfaceGroup_c, &TKSmartCardATRInterfaceGroup_m, "TKSmartCardATRInterfaceGroup", "NSObject", P_TKSmartCardATRInterfaceGroup, M_TKSmartCardATRInterfaceGroup, 0},
    {&TKSmartCardPINFormat_c, &TKSmartCardPINFormat_m, "TKSmartCardPINFormat", "NSObject", P_TKSmartCardPINFormat, M_TKSmartCardPINFormat, 0},
    {&TKSmartCardSlot_c, &TKSmartCardSlot_m, "TKSmartCardSlot", "NSObject", P_TKSmartCardSlot, M_TKSmartCardSlot, 0},
    {&TKToken_c, &TKToken_m, "TKToken", "NSObject", P_TKToken, M_TKToken, 0},
    {&TKSmartCardToken_c, &TKSmartCardToken_m, "TKSmartCardToken", "TKToken", P_TKSmartCardToken, M_TKSmartCardToken, 0},
    {&TKTokenDriver_c, &TKTokenDriver_m, "TKTokenDriver", "NSObject", P_TKTokenDriver, M_TKTokenDriver, 0},
    {&TKSmartCardTokenDriver_c, &TKSmartCardTokenDriver_m, "TKSmartCardTokenDriver", "TKTokenDriver", P_TKSmartCardTokenDriver, M_TKSmartCardTokenDriver, 0},
    {&TKTokenSession_c, &TKTokenSession_m, "TKTokenSession", "NSObject", P_TKTokenSession, M_TKTokenSession, 0},
    {&TKSmartCardTokenSession_c, &TKSmartCardTokenSession_m, "TKSmartCardTokenSession", "TKTokenSession", P_TKSmartCardTokenSession, M_TKSmartCardTokenSession, 0},
    {&TKSmartCardUserInteraction_c, &TKSmartCardUserInteraction_m, "TKSmartCardUserInteraction", "NSObject", P_TKSmartCardUserInteraction, M_TKSmartCardUserInteraction, 0},
    {&TKSmartCardUserInteractionForPINOperation_c, &TKSmartCardUserInteractionForPINOperation_m, "TKSmartCardUserInteractionForPINOperation", "TKSmartCardUserInteraction", P_TKSmartCardUserInteractionForPINOperation, M_TKSmartCardUserInteractionForPINOperation, 0},
    {&TKSmartCardUserInteractionForSecurePINChange_c, &TKSmartCardUserInteractionForSecurePINChange_m, "TKSmartCardUserInteractionForSecurePINChange", "TKSmartCardUserInteractionForPINOperation", P_TKSmartCardUserInteractionForSecurePINChange, M_TKSmartCardUserInteractionForSecurePINChange, 0},
    {&TKSmartCardUserInteractionForSecurePINVerification_c, &TKSmartCardUserInteractionForSecurePINVerification_m, "TKSmartCardUserInteractionForSecurePINVerification", "TKSmartCardUserInteractionForPINOperation", P_TKSmartCardUserInteractionForSecurePINVerification, M_TKSmartCardUserInteractionForSecurePINVerification, 0},
    {&TKTokenAuthOperation_c, &TKTokenAuthOperation_m, "TKTokenAuthOperation", "NSObject", P_TKTokenAuthOperation, M_TKTokenAuthOperation, 0},
    {&TKTokenConfiguration_c, &TKTokenConfiguration_m, "TKTokenConfiguration", "NSObject", P_TKTokenConfiguration, M_TKTokenConfiguration, 0},
    {&TKTokenDriverConfiguration_c, &TKTokenDriverConfiguration_m, "TKTokenDriverConfiguration", "NSObject", P_TKTokenDriverConfiguration, M_TKTokenDriverConfiguration, 0},
    {&TKTokenKeyAlgorithm_c, &TKTokenKeyAlgorithm_m, "TKTokenKeyAlgorithm", "NSObject", P_TKTokenKeyAlgorithm, M_TKTokenKeyAlgorithm, 0},
    {&TKTokenKeyExchangeParameters_c, &TKTokenKeyExchangeParameters_m, "TKTokenKeyExchangeParameters", "NSObject", P_TKTokenKeyExchangeParameters, M_TKTokenKeyExchangeParameters, 0},
    {&TKTokenKeychainItem_c, &TKTokenKeychainItem_m, "TKTokenKeychainItem", "NSObject", P_TKTokenKeychainItem, M_TKTokenKeychainItem, 0},
    {&TKTokenKeychainCertificate_c, &TKTokenKeychainCertificate_m, "TKTokenKeychainCertificate", "TKTokenKeychainItem", P_TKTokenKeychainCertificate, M_TKTokenKeychainCertificate, 0},
    {&TKTokenKeychainContents_c, &TKTokenKeychainContents_m, "TKTokenKeychainContents", "NSObject", P_TKTokenKeychainContents, M_TKTokenKeychainContents, 0},
    {&TKTokenKeychainKey_c, &TKTokenKeychainKey_m, "TKTokenKeychainKey", "TKTokenKeychainItem", P_TKTokenKeychainKey, M_TKTokenKeychainKey, 0},
    {&TKTokenPasswordAuthOperation_c, &TKTokenPasswordAuthOperation_m, "TKTokenPasswordAuthOperation", "TKTokenAuthOperation", P_TKTokenPasswordAuthOperation, M_TKTokenPasswordAuthOperation, 0},
    {&TKTokenSmartCardPINAuthOperation_c, &TKTokenSmartCardPINAuthOperation_m, "TKTokenSmartCardPINAuthOperation", "TKTokenAuthOperation", P_TKTokenSmartCardPINAuthOperation, M_TKTokenSmartCardPINAuthOperation, 0},
    {&TKTokenWatcherTokenInfo_c, &TKTokenWatcherTokenInfo_m, "TKTokenWatcherTokenInfo", "NSObject", P_TKTokenWatcherTokenInfo, M_TKTokenWatcherTokenInfo, 0},
    {&DDMatchCalendarEvent_c, &DDMatchCalendarEvent_m, "DDMatchCalendarEvent", "DDMatch", P_DDMatchCalendarEvent, M_DDMatchCalendarEvent, 0},
    {&DDMatchFlightNumber_c, &DDMatchFlightNumber_m, "DDMatchFlightNumber", "DDMatch", P_DDMatchFlightNumber, M_DDMatchFlightNumber, 0},
    {&DDMatchMoneyAmount_c, &DDMatchMoneyAmount_m, "DDMatchMoneyAmount", "DDMatch", P_DDMatchMoneyAmount, M_DDMatchMoneyAmount, 0},
    {&DDMatchPostalAddress_c, &DDMatchPostalAddress_m, "DDMatchPostalAddress", "DDMatch", P_DDMatchPostalAddress, M_DDMatchPostalAddress, 0},
    {&DDMatchShipmentTrackingNumber_c, &DDMatchShipmentTrackingNumber_m, "DDMatchShipmentTrackingNumber", "DDMatch", P_DDMatchShipmentTrackingNumber, M_DDMatchShipmentTrackingNumber, 0},
    {&DRBurnProgressPanel_c, &DRBurnProgressPanel_m, "DRBurnProgressPanel", "NSPanel", P_DRBurnProgressPanel, M_DRBurnProgressPanel, 0},
    {&DRSetupPanel_c, &DRSetupPanel_m, "DRSetupPanel", "NSPanel", P_DRSetupPanel, M_DRSetupPanel, 0},
    {&DRBurnSetupPanel_c, &DRBurnSetupPanel_m, "DRBurnSetupPanel", "DRSetupPanel", P_DRBurnSetupPanel, M_DRBurnSetupPanel, 0},
    {&DREraseProgressPanel_c, &DREraseProgressPanel_m, "DREraseProgressPanel", "NSPanel", P_DREraseProgressPanel, M_DREraseProgressPanel, 0},
    {&DREraseSetupPanel_c, &DREraseSetupPanel_m, "DREraseSetupPanel", "DRSetupPanel", P_DREraseSetupPanel, M_DREraseSetupPanel, 0},
    {&EKObject_c, &EKObject_m, "EKObject", "NSObject", P_EKObject, M_EKObject, 0},
    {&EKCalendarItem_c, &EKCalendarItem_m, "EKCalendarItem", "EKObject", P_EKCalendarItem, M_EKCalendarItem, 0},
    {&EKVirtualConferenceDescriptor_c, &EKVirtualConferenceDescriptor_m, "EKVirtualConferenceDescriptor", "NSObject", P_EKVirtualConferenceDescriptor, M_EKVirtualConferenceDescriptor, 0},
    {&EKVirtualConferenceProvider_c, &EKVirtualConferenceProvider_m, "EKVirtualConferenceProvider", "NSObject", P_EKVirtualConferenceProvider, M_EKVirtualConferenceProvider, 0},
    {&EKVirtualConferenceRoomTypeDescriptor_c, &EKVirtualConferenceRoomTypeDescriptor_m, "EKVirtualConferenceRoomTypeDescriptor", "NSObject", P_EKVirtualConferenceRoomTypeDescriptor, M_EKVirtualConferenceRoomTypeDescriptor, 0},
    {&EKVirtualConferenceURLDescriptor_c, &EKVirtualConferenceURLDescriptor_m, "EKVirtualConferenceURLDescriptor", "NSObject", P_EKVirtualConferenceURLDescriptor, M_EKVirtualConferenceURLDescriptor, 0},
    {&EPDeveloperTool_c, &EPDeveloperTool_m, "EPDeveloperTool", "NSObject", P_EPDeveloperTool, M_EPDeveloperTool, 0},
    {&EPExecutionPolicy_c, &EPExecutionPolicy_m, "EPExecutionPolicy", "NSObject", P_EPExecutionPolicy, M_EPExecutionPolicy, 0},
    {&EAAccessory_c, &EAAccessory_m, "EAAccessory", "NSObject", P_EAAccessory, M_EAAccessory, 0},
    {&EAAccessoryManager_c, &EAAccessoryManager_m, "EAAccessoryManager", "NSObject", P_EAAccessoryManager, M_EAAccessoryManager, 0},
    {&EASession_c, &EASession_m, "EASession", "NSObject", P_EASession, M_EASession, 0},
    {&FSVolumeHandlerResult_c, &FSVolumeHandlerResult_m, "FSVolumeHandlerResult", "NSObject", P_FSVolumeHandlerResult, M_FSVolumeHandlerResult, 0},
    {&FSActivateResult_c, &FSActivateResult_m, "FSActivateResult", "FSVolumeHandlerResult", P_FSActivateResult, M_FSActivateResult, 0},
    {&FSResource_c, &FSResource_m, "FSResource", "NSObject", P_FSResource, M_FSResource, 0},
    {&FSBlockDeviceResource_c, &FSBlockDeviceResource_m, "FSBlockDeviceResource", "FSResource", P_FSBlockDeviceResource, M_FSBlockDeviceResource, 0},
    {&FSBlockmapResult_c, &FSBlockmapResult_m, "FSBlockmapResult", "FSVolumeHandlerResult", P_FSBlockmapResult, M_FSBlockmapResult, 0},
    {&FSCheckAccessResult_c, &FSCheckAccessResult_m, "FSCheckAccessResult", "FSVolumeHandlerResult", P_FSCheckAccessResult, M_FSCheckAccessResult, 0},
    {&FSCompleteIOResult_c, &FSCompleteIOResult_m, "FSCompleteIOResult", "FSVolumeHandlerResult", P_FSCompleteIOResult, M_FSCompleteIOResult, 0},
    {&FSContext_c, &FSContext_m, "FSContext", "NSObject", P_FSContext, M_FSContext, 0},
    {&FSCreateItemResult_c, &FSCreateItemResult_m, "FSCreateItemResult", "FSVolumeHandlerResult", P_FSCreateItemResult, M_FSCreateItemResult, 0},
    {&FSCreateFileKOIOResult_c, &FSCreateFileKOIOResult_m, "FSCreateFileKOIOResult", "FSCreateItemResult", P_FSCreateFileKOIOResult, M_FSCreateFileKOIOResult, 0},
    {&FSCreateLinkResult_c, &FSCreateLinkResult_m, "FSCreateLinkResult", "FSVolumeHandlerResult", P_FSCreateLinkResult, M_FSCreateLinkResult, 0},
    {&FSCreateSymlinkResult_c, &FSCreateSymlinkResult_m, "FSCreateSymlinkResult", "FSCreateItemResult", P_FSCreateSymlinkResult, M_FSCreateSymlinkResult, 0},
    {&FSDeactivateItemResult_c, &FSDeactivateItemResult_m, "FSDeactivateItemResult", "FSVolumeHandlerResult", P_FSDeactivateItemResult, M_FSDeactivateItemResult, 0},
    {&FSDirectoryEntryPacker_c, &FSDirectoryEntryPacker_m, "FSDirectoryEntryPacker", "NSObject", P_FSDirectoryEntryPacker, M_FSDirectoryEntryPacker, 0},
    {&FSEntityIdentifier_c, &FSEntityIdentifier_m, "FSEntityIdentifier", "NSObject", P_FSEntityIdentifier, M_FSEntityIdentifier, 0},
    {&FSEnumerateDirectoryResult_c, &FSEnumerateDirectoryResult_m, "FSEnumerateDirectoryResult", "FSVolumeHandlerResult", P_FSEnumerateDirectoryResult, M_FSEnumerateDirectoryResult, 0},
    {&FSExtentPacker_c, &FSExtentPacker_m, "FSExtentPacker", "NSObject", P_FSExtentPacker, M_FSExtentPacker, 0},
    {&FSFileSystem_c, &FSFileSystem_m, "FSFileSystem", "NSObject", P_FSFileSystem, M_FSFileSystem, 0},
    {&FSFreeSpace_c, &FSFreeSpace_m, "FSFreeSpace", "NSObject", P_FSFreeSpace, M_FSFreeSpace, 0},
    {&FSGenericURLResource_c, &FSGenericURLResource_m, "FSGenericURLResource", "FSResource", P_FSGenericURLResource, M_FSGenericURLResource, 0},
    {&FSGetAttributesResult_c, &FSGetAttributesResult_m, "FSGetAttributesResult", "FSVolumeHandlerResult", P_FSGetAttributesResult, M_FSGetAttributesResult, 0},
    {&FSGetXattrResult_c, &FSGetXattrResult_m, "FSGetXattrResult", "FSVolumeHandlerResult", P_FSGetXattrResult, M_FSGetXattrResult, 0},
    {&FSItemGetAttributesRequest_c, &FSItemGetAttributesRequest_m, "FSItemGetAttributesRequest", "NSObject", P_FSItemGetAttributesRequest, M_FSItemGetAttributesRequest, 0},
    {&FSItemSetAttributesRequest_c, &FSItemSetAttributesRequest_m, "FSItemSetAttributesRequest", "FSItemAttributes", P_FSItemSetAttributesRequest, M_FSItemSetAttributesRequest, 0},
    {&FSListXattrsResult_c, &FSListXattrsResult_m, "FSListXattrsResult", "FSVolumeHandlerResult", P_FSListXattrsResult, M_FSListXattrsResult, 0},
    {&FSLookupItemResult_c, &FSLookupItemResult_m, "FSLookupItemResult", "FSVolumeHandlerResult", P_FSLookupItemResult, M_FSLookupItemResult, 0},
    {&FSLookupItemKOIOResult_c, &FSLookupItemKOIOResult_m, "FSLookupItemKOIOResult", "FSLookupItemResult", P_FSLookupItemKOIOResult, M_FSLookupItemKOIOResult, 0},
    {&FSMetadataRange_c, &FSMetadataRange_m, "FSMetadataRange", "NSObject", P_FSMetadataRange, M_FSMetadataRange, 0},
    {&FSModuleIdentity_c, &FSModuleIdentity_m, "FSModuleIdentity", "NSObject", P_FSModuleIdentity, M_FSModuleIdentity, 0},
    {&FSMutableFileDataBuffer_c, &FSMutableFileDataBuffer_m, "FSMutableFileDataBuffer", "NSObject", P_FSMutableFileDataBuffer, M_FSMutableFileDataBuffer, 0},
    {&FSOpenItemResult_c, &FSOpenItemResult_m, "FSOpenItemResult", "FSVolumeHandlerResult", P_FSOpenItemResult, M_FSOpenItemResult, 0},
    {&FSPathURLResource_c, &FSPathURLResource_m, "FSPathURLResource", "FSResource", P_FSPathURLResource, M_FSPathURLResource, 0},
    {&FSPreallocateResult_c, &FSPreallocateResult_m, "FSPreallocateResult", "FSVolumeHandlerResult", P_FSPreallocateResult, M_FSPreallocateResult, 0},
    {&FSPreallocateKOIOResult_c, &FSPreallocateKOIOResult_m, "FSPreallocateKOIOResult", "FSPreallocateResult", P_FSPreallocateKOIOResult, M_FSPreallocateKOIOResult, 0},
    {&FSReadFileResult_c, &FSReadFileResult_m, "FSReadFileResult", "FSVolumeHandlerResult", P_FSReadFileResult, M_FSReadFileResult, 0},
    {&FSReadSymlinkResult_c, &FSReadSymlinkResult_m, "FSReadSymlinkResult", "FSVolumeHandlerResult", P_FSReadSymlinkResult, M_FSReadSymlinkResult, 0},
    {&FSRemoveItemResult_c, &FSRemoveItemResult_m, "FSRemoveItemResult", "FSVolumeHandlerResult", P_FSRemoveItemResult, M_FSRemoveItemResult, 0},
    {&FSRenameItemResult_c, &FSRenameItemResult_m, "FSRenameItemResult", "FSVolumeHandlerResult", P_FSRenameItemResult, M_FSRenameItemResult, 0},
    {&FSSeekRegionResult_c, &FSSeekRegionResult_m, "FSSeekRegionResult", "FSVolumeHandlerResult", P_FSSeekRegionResult, M_FSSeekRegionResult, 0},
    {&FSSetAttributesResult_c, &FSSetAttributesResult_m, "FSSetAttributesResult", "FSVolumeHandlerResult", P_FSSetAttributesResult, M_FSSetAttributesResult, 0},
    {&FSSetXattrResult_c, &FSSetXattrResult_m, "FSSetXattrResult", "FSVolumeHandlerResult", P_FSSetXattrResult, M_FSSetXattrResult, 0},
    {&FSTask_c, &FSTask_m, "FSTask", "NSObject", P_FSTask, M_FSTask, 0},
    {&FSTaskOptions_c, &FSTaskOptions_m, "FSTaskOptions", "NSObject", P_FSTaskOptions, M_FSTaskOptions, 0},
    {&FSUpgradeItemResult_c, &FSUpgradeItemResult_m, "FSUpgradeItemResult", "FSVolumeHandlerResult", P_FSUpgradeItemResult, M_FSUpgradeItemResult, 0},
    {&FSVolumeRenameResult_c, &FSVolumeRenameResult_m, "FSVolumeRenameResult", "FSVolumeHandlerResult", P_FSVolumeRenameResult, M_FSVolumeRenameResult, 0},
    {&FSWriteFileResult_c, &FSWriteFileResult_m, "FSWriteFileResult", "FSVolumeHandlerResult", P_FSWriteFileResult, M_FSWriteFileResult, 0},
    {&NSFileProviderExtension_c, &NSFileProviderExtension_m, "NSFileProviderExtension", "NSObject", P_NSFileProviderExtension, M_NSFileProviderExtension, 0},
    {&NSFileProviderKnownFolderLocation_c, &NSFileProviderKnownFolderLocation_m, "NSFileProviderKnownFolderLocation", "NSObject", P_NSFileProviderKnownFolderLocation, M_NSFileProviderKnownFolderLocation, 0},
    {&NSFileProviderKnownFolderLocations_c, &NSFileProviderKnownFolderLocations_m, "NSFileProviderKnownFolderLocations", "NSObject", P_NSFileProviderKnownFolderLocations, M_NSFileProviderKnownFolderLocations, 0},
    {&NSFileProviderRequest_c, &NSFileProviderRequest_m, "NSFileProviderRequest", "NSObject", P_NSFileProviderRequest, M_NSFileProviderRequest, 0},
    {&NSFileProviderStringSearchRequest_c, &NSFileProviderStringSearchRequest_m, "NSFileProviderStringSearchRequest", "NSObject", P_NSFileProviderStringSearchRequest, M_NSFileProviderStringSearchRequest, 0},
    {&FPUIActionExtensionContext_c, &FPUIActionExtensionContext_m, "FPUIActionExtensionContext", "NSExtensionContext", P_FPUIActionExtensionContext, M_FPUIActionExtensionContext, 0},
    {&FPUIActionExtensionViewController_c, &FPUIActionExtensionViewController_m, "FPUIActionExtensionViewController", "NSViewController", P_FPUIActionExtensionViewController, M_FPUIActionExtensionViewController, 0},
    {&GLKBaseEffect_c, &GLKBaseEffect_m, "GLKBaseEffect", "NSObject", P_GLKBaseEffect, M_GLKBaseEffect, 0},
    {&GLKEffectProperty_c, &GLKEffectProperty_m, "GLKEffectProperty", "NSObject", P_GLKEffectProperty, M_GLKEffectProperty, 0},
    {&GLKEffectPropertyFog_c, &GLKEffectPropertyFog_m, "GLKEffectPropertyFog", "GLKEffectProperty", P_GLKEffectPropertyFog, M_GLKEffectPropertyFog, 0},
    {&GLKEffectPropertyLight_c, &GLKEffectPropertyLight_m, "GLKEffectPropertyLight", "GLKEffectProperty", P_GLKEffectPropertyLight, M_GLKEffectPropertyLight, 0},
    {&GLKEffectPropertyMaterial_c, &GLKEffectPropertyMaterial_m, "GLKEffectPropertyMaterial", "GLKEffectProperty", P_GLKEffectPropertyMaterial, M_GLKEffectPropertyMaterial, 0},
    {&GLKEffectPropertyTexture_c, &GLKEffectPropertyTexture_m, "GLKEffectPropertyTexture", "GLKEffectProperty", P_GLKEffectPropertyTexture, M_GLKEffectPropertyTexture, 0},
    {&GLKEffectPropertyTransform_c, &GLKEffectPropertyTransform_m, "GLKEffectPropertyTransform", "GLKEffectProperty", P_GLKEffectPropertyTransform, M_GLKEffectPropertyTransform, 0},
    {&GLKMesh_c, &GLKMesh_m, "GLKMesh", "NSObject", P_GLKMesh, M_GLKMesh, 0},
    {&GLKMeshBuffer_c, &GLKMeshBuffer_m, "GLKMeshBuffer", "NSObject", P_GLKMeshBuffer, M_GLKMeshBuffer, 0},
    {&GLKMeshBufferAllocator_c, &GLKMeshBufferAllocator_m, "GLKMeshBufferAllocator", "NSObject", P_GLKMeshBufferAllocator, M_GLKMeshBufferAllocator, 0},
    {&GLKReflectionMapEffect_c, &GLKReflectionMapEffect_m, "GLKReflectionMapEffect", "GLKBaseEffect", P_GLKReflectionMapEffect, M_GLKReflectionMapEffect, 0},
    {&GLKSkyboxEffect_c, &GLKSkyboxEffect_m, "GLKSkyboxEffect", "NSObject", P_GLKSkyboxEffect, M_GLKSkyboxEffect, 0},
    {&GLKSubmesh_c, &GLKSubmesh_m, "GLKSubmesh", "NSObject", P_GLKSubmesh, M_GLKSubmesh, 0},
    {&GLKTextureInfo_c, &GLKTextureInfo_m, "GLKTextureInfo", "NSObject", P_GLKTextureInfo, M_GLKTextureInfo, 0},
    {&GLKTextureLoader_c, &GLKTextureLoader_m, "GLKTextureLoader", "NSObject", P_GLKTextureLoader, M_GLKTextureLoader, 0},
    {&GKChallengeDefinition_c, &GKChallengeDefinition_m, "GKChallengeDefinition", "NSObject", P_GKChallengeDefinition, M_GKChallengeDefinition, 0},
    {&GKGameActivity_c, &GKGameActivity_m, "GKGameActivity", "NSObject", P_GKGameActivity, M_GKGameActivity, 0},
    {&GKGameActivityDefinition_c, &GKGameActivityDefinition_m, "GKGameActivityDefinition", "NSObject", P_GKGameActivityDefinition, M_GKGameActivityDefinition, 0},
    {&GKRandomSource_c, &GKRandomSource_m, "GKRandomSource", "NSObject", P_GKRandomSource, M_GKRandomSource, 0},
    {&GKARC4RandomSource_c, &GKARC4RandomSource_m, "GKARC4RandomSource", "GKRandomSource", P_GKARC4RandomSource, M_GKARC4RandomSource, 0},
    {&GKComponent_c, &GKComponent_m, "GKComponent", "NSObject", P_GKComponent, M_GKComponent, 0},
    {&GKAgent_c, &GKAgent_m, "GKAgent", "GKComponent", P_GKAgent, M_GKAgent, 0},
    {&GKAgent2D_c, &GKAgent2D_m, "GKAgent2D", "GKAgent", P_GKAgent2D, M_GKAgent2D, 0},
    {&GKAgent3D_c, &GKAgent3D_m, "GKAgent3D", "GKAgent", P_GKAgent3D, M_GKAgent3D, 0},
    {&GKBehavior_c, &GKBehavior_m, "GKBehavior", "NSObject", P_GKBehavior, M_GKBehavior, 0},
    {&GKBillowNoiseSource_c, &GKBillowNoiseSource_m, "GKBillowNoiseSource", "GKCoherentNoiseSource", P_GKBillowNoiseSource, M_GKBillowNoiseSource, 0},
    {&GKCheckerboardNoiseSource_c, &GKCheckerboardNoiseSource_m, "GKCheckerboardNoiseSource", "GKNoiseSource", P_GKCheckerboardNoiseSource, M_GKCheckerboardNoiseSource, 0},
    {&GKObstacle_c, &GKObstacle_m, "GKObstacle", "NSObject", P_GKObstacle, M_GKObstacle, 0},
    {&GKCircleObstacle_c, &GKCircleObstacle_m, "GKCircleObstacle", "GKObstacle", P_GKCircleObstacle, M_GKCircleObstacle, 0},
    {&GKComponentSystem_c, &GKComponentSystem_m, "GKComponentSystem", "NSObject", P_GKComponentSystem, M_GKComponentSystem, 0},
    {&GKCompositeBehavior_c, &GKCompositeBehavior_m, "GKCompositeBehavior", "GKBehavior", P_GKCompositeBehavior, M_GKCompositeBehavior, 0},
    {&GKConstantNoiseSource_c, &GKConstantNoiseSource_m, "GKConstantNoiseSource", "GKNoiseSource", P_GKConstantNoiseSource, M_GKConstantNoiseSource, 0},
    {&GKCylindersNoiseSource_c, &GKCylindersNoiseSource_m, "GKCylindersNoiseSource", "GKNoiseSource", P_GKCylindersNoiseSource, M_GKCylindersNoiseSource, 0},
    {&GKDecisionNode_c, &GKDecisionNode_m, "GKDecisionNode", "NSObject", P_GKDecisionNode, M_GKDecisionNode, 0},
    {&GKDecisionTree_c, &GKDecisionTree_m, "GKDecisionTree", "NSObject", P_GKDecisionTree, M_GKDecisionTree, 0},
    {&GKEntity_c, &GKEntity_m, "GKEntity", "NSObject", P_GKEntity, M_GKEntity, 0},
    {&GKRandomDistribution_c, &GKRandomDistribution_m, "GKRandomDistribution", "NSObject", P_GKRandomDistribution, M_GKRandomDistribution, 0},
    {&GKGaussianDistribution_c, &GKGaussianDistribution_m, "GKGaussianDistribution", "GKRandomDistribution", P_GKGaussianDistribution, M_GKGaussianDistribution, 0},
    {&GKGoal_c, &GKGoal_m, "GKGoal", "NSObject", P_GKGoal, M_GKGoal, 0},
    {&GKGraph_c, &GKGraph_m, "GKGraph", "NSObject", P_GKGraph, M_GKGraph, 0},
    {&GKGraphNode_c, &GKGraphNode_m, "GKGraphNode", "NSObject", P_GKGraphNode, M_GKGraphNode, 0},
    {&GKGraphNode2D_c, &GKGraphNode2D_m, "GKGraphNode2D", "GKGraphNode", P_GKGraphNode2D, M_GKGraphNode2D, 0},
    {&GKGraphNode3D_c, &GKGraphNode3D_m, "GKGraphNode3D", "GKGraphNode", P_GKGraphNode3D, M_GKGraphNode3D, 0},
    {&GKGridGraph_c, &GKGridGraph_m, "GKGridGraph", "GKGraph", P_GKGridGraph, M_GKGridGraph, 0},
    {&GKGridGraphNode_c, &GKGridGraphNode_m, "GKGridGraphNode", "GKGraphNode", P_GKGridGraphNode, M_GKGridGraphNode, 0},
    {&GKLinearCongruentialRandomSource_c, &GKLinearCongruentialRandomSource_m, "GKLinearCongruentialRandomSource", "GKRandomSource", P_GKLinearCongruentialRandomSource, M_GKLinearCongruentialRandomSource, 0},
    {&GKMersenneTwisterRandomSource_c, &GKMersenneTwisterRandomSource_m, "GKMersenneTwisterRandomSource", "GKRandomSource", P_GKMersenneTwisterRandomSource, M_GKMersenneTwisterRandomSource, 0},
    {&GKMeshGraph_c, &GKMeshGraph_m, "GKMeshGraph", "GKGraph", P_GKMeshGraph, M_GKMeshGraph, 0},
    {&GKMinmaxStrategist_c, &GKMinmaxStrategist_m, "GKMinmaxStrategist", "NSObject", P_GKMinmaxStrategist, M_GKMinmaxStrategist, 0},
    {&GKMonteCarloStrategist_c, &GKMonteCarloStrategist_m, "GKMonteCarloStrategist", "NSObject", P_GKMonteCarloStrategist, M_GKMonteCarloStrategist, 0},
    {&GKRule_c, &GKRule_m, "GKRule", "NSObject", P_GKRule, M_GKRule, 0},
    {&GKNSPredicateRule_c, &GKNSPredicateRule_m, "GKNSPredicateRule", "GKRule", P_GKNSPredicateRule, M_GKNSPredicateRule, 0},
    {&GKObstacleGraph_c, &GKObstacleGraph_m, "GKObstacleGraph", "GKGraph", P_GKObstacleGraph, M_GKObstacleGraph, 0},
    {&GKOctree_c, &GKOctree_m, "GKOctree", "NSObject", P_GKOctree, M_GKOctree, 0},
    {&GKOctreeNode_c, &GKOctreeNode_m, "GKOctreeNode", "NSObject", P_GKOctreeNode, M_GKOctreeNode, 0},
    {&GKPath_c, &GKPath_m, "GKPath", "NSObject", P_GKPath, M_GKPath, 0},
    {&GKPolygonObstacle_c, &GKPolygonObstacle_m, "GKPolygonObstacle", "GKObstacle", P_GKPolygonObstacle, M_GKPolygonObstacle, 0},
    {&GKQuadtree_c, &GKQuadtree_m, "GKQuadtree", "NSObject", P_GKQuadtree, M_GKQuadtree, 0},
    {&GKQuadtreeNode_c, &GKQuadtreeNode_m, "GKQuadtreeNode", "NSObject", P_GKQuadtreeNode, M_GKQuadtreeNode, 0},
    {&GKRTree_c, &GKRTree_m, "GKRTree", "NSObject", P_GKRTree, M_GKRTree, 0},
    {&GKRidgedNoiseSource_c, &GKRidgedNoiseSource_m, "GKRidgedNoiseSource", "GKCoherentNoiseSource", P_GKRidgedNoiseSource, M_GKRidgedNoiseSource, 0},
    {&GKRuleSystem_c, &GKRuleSystem_m, "GKRuleSystem", "NSObject", P_GKRuleSystem, M_GKRuleSystem, 0},
    {&GKSCNNodeComponent_c, &GKSCNNodeComponent_m, "GKSCNNodeComponent", "GKComponent", P_GKSCNNodeComponent, M_GKSCNNodeComponent, 0},
    {&GKSKNodeComponent_c, &GKSKNodeComponent_m, "GKSKNodeComponent", "GKComponent", P_GKSKNodeComponent, M_GKSKNodeComponent, 0},
    {&GKScene_c, &GKScene_m, "GKScene", "NSObject", P_GKScene, M_GKScene, 0},
    {&GKShuffledDistribution_c, &GKShuffledDistribution_m, "GKShuffledDistribution", "GKRandomDistribution", P_GKShuffledDistribution, M_GKShuffledDistribution, 0},
    {&GKSphereObstacle_c, &GKSphereObstacle_m, "GKSphereObstacle", "GKObstacle", P_GKSphereObstacle, M_GKSphereObstacle, 0},
    {&GKSpheresNoiseSource_c, &GKSpheresNoiseSource_m, "GKSpheresNoiseSource", "GKNoiseSource", P_GKSpheresNoiseSource, M_GKSpheresNoiseSource, 0},
    {&GKState_c, &GKState_m, "GKState", "NSObject", P_GKState, M_GKState, 0},
    {&GKStateMachine_c, &GKStateMachine_m, "GKStateMachine", "NSObject", P_GKStateMachine, M_GKStateMachine, 0},
    {&GKVoronoiNoiseSource_c, &GKVoronoiNoiseSource_m, "GKVoronoiNoiseSource", "GKNoiseSource", P_GKVoronoiNoiseSource, M_GKVoronoiNoiseSource, 0},
    {&IOUSBHostCIControllerStateMachine_c, &IOUSBHostCIControllerStateMachine_m, "IOUSBHostCIControllerStateMachine", "NSObject", P_IOUSBHostCIControllerStateMachine, M_IOUSBHostCIControllerStateMachine, 0},
    {&IOUSBHostCIPortStateMachine_c, &IOUSBHostCIPortStateMachine_m, "IOUSBHostCIPortStateMachine", "NSObject", P_IOUSBHostCIPortStateMachine, M_IOUSBHostCIPortStateMachine, 0},
    {&IOUSBHostIOSource_c, &IOUSBHostIOSource_m, "IOUSBHostIOSource", "NSObject", P_IOUSBHostIOSource, M_IOUSBHostIOSource, 0},
    {&IOUSBHostPipe_c, &IOUSBHostPipe_m, "IOUSBHostPipe", "IOUSBHostIOSource", P_IOUSBHostPipe, M_IOUSBHostPipe, 0},
    {&IOUSBHostStream_c, &IOUSBHostStream_m, "IOUSBHostStream", "IOUSBHostIOSource", P_IOUSBHostStream, M_IOUSBHostStream, 0},
    {&ILClassificationRequest_c, &ILClassificationRequest_m, "ILClassificationRequest", "NSObject", P_ILClassificationRequest, M_ILClassificationRequest, 0},
    {&ILCallClassificationRequest_c, &ILCallClassificationRequest_m, "ILCallClassificationRequest", "ILClassificationRequest", P_ILCallClassificationRequest, M_ILCallClassificationRequest, 0},
    {&ILCommunication_c, &ILCommunication_m, "ILCommunication", "NSObject", P_ILCommunication, M_ILCommunication, 0},
    {&ILCallCommunication_c, &ILCallCommunication_m, "ILCallCommunication", "ILCommunication", P_ILCallCommunication, M_ILCallCommunication, 0},
    {&ILClassificationResponse_c, &ILClassificationResponse_m, "ILClassificationResponse", "NSObject", P_ILClassificationResponse, M_ILClassificationResponse, 0},
    {&ILMessageClassificationRequest_c, &ILMessageClassificationRequest_m, "ILMessageClassificationRequest", "ILClassificationRequest", P_ILMessageClassificationRequest, M_ILMessageClassificationRequest, 0},
    {&ILMessageCommunication_c, &ILMessageCommunication_m, "ILMessageCommunication", "ILCommunication", P_ILMessageCommunication, M_ILMessageCommunication, 0},
    {&ILMessageFilterCapabilitiesQueryRequest_c, &ILMessageFilterCapabilitiesQueryRequest_m, "ILMessageFilterCapabilitiesQueryRequest", "NSObject", P_ILMessageFilterCapabilitiesQueryRequest, M_ILMessageFilterCapabilitiesQueryRequest, 0},
    {&ILMessageFilterCapabilitiesQueryResponse_c, &ILMessageFilterCapabilitiesQueryResponse_m, "ILMessageFilterCapabilitiesQueryResponse", "NSObject", P_ILMessageFilterCapabilitiesQueryResponse, M_ILMessageFilterCapabilitiesQueryResponse, 0},
    {&ILMessageFilterExtension_c, &ILMessageFilterExtension_m, "ILMessageFilterExtension", "NSObject", P_ILMessageFilterExtension, M_ILMessageFilterExtension, 0},
    {&ILMessageFilterExtensionContext_c, &ILMessageFilterExtensionContext_m, "ILMessageFilterExtensionContext", "NSExtensionContext", P_ILMessageFilterExtensionContext, M_ILMessageFilterExtensionContext, 0},
    {&ILMessageFilterQueryRequest_c, &ILMessageFilterQueryRequest_m, "ILMessageFilterQueryRequest", "NSObject", P_ILMessageFilterQueryRequest, M_ILMessageFilterQueryRequest, 0},
    {&ILMessageFilterQueryResponse_c, &ILMessageFilterQueryResponse_m, "ILMessageFilterQueryResponse", "NSObject", P_ILMessageFilterQueryResponse, M_ILMessageFilterQueryResponse, 0},
    {&ILNetworkResponse_c, &ILNetworkResponse_m, "ILNetworkResponse", "NSObject", P_ILNetworkResponse, M_ILNetworkResponse, 0},
    {&LPLinkView_c, &LPLinkView_m, "LPLinkView", "NSView", P_LPLinkView, M_LPLinkView, 0},
    {&LSLinkSecurityManager_c, &LSLinkSecurityManager_m, "LSLinkSecurityManager", "NSObject", P_LSLinkSecurityManager, M_LSLinkSecurityManager, 0},
    {&LADomainState_c, &LADomainState_m, "LADomainState", "NSObject", P_LADomainState, M_LADomainState, 0},
    {&LADomainStateBiometry_c, &LADomainStateBiometry_m, "LADomainStateBiometry", "NSObject", P_LADomainStateBiometry, M_LADomainStateBiometry, 0},
    {&LADomainStateCompanion_c, &LADomainStateCompanion_m, "LADomainStateCompanion", "NSObject", P_LADomainStateCompanion, M_LADomainStateCompanion, 0},
    {&LAEnvironment_c, &LAEnvironment_m, "LAEnvironment", "NSObject", P_LAEnvironment, M_LAEnvironment, 0},
    {&LAEnvironmentMechanism_c, &LAEnvironmentMechanism_m, "LAEnvironmentMechanism", "NSObject", P_LAEnvironmentMechanism, M_LAEnvironmentMechanism, 0},
    {&LAEnvironmentMechanismBiometry_c, &LAEnvironmentMechanismBiometry_m, "LAEnvironmentMechanismBiometry", "LAEnvironmentMechanism", P_LAEnvironmentMechanismBiometry, M_LAEnvironmentMechanismBiometry, 0},
    {&LAEnvironmentMechanismCompanion_c, &LAEnvironmentMechanismCompanion_m, "LAEnvironmentMechanismCompanion", "LAEnvironmentMechanism", P_LAEnvironmentMechanismCompanion, M_LAEnvironmentMechanismCompanion, 0},
    {&LAEnvironmentMechanismUserPassword_c, &LAEnvironmentMechanismUserPassword_m, "LAEnvironmentMechanismUserPassword", "LAEnvironmentMechanism", P_LAEnvironmentMechanismUserPassword, M_LAEnvironmentMechanismUserPassword, 0},
    {&LAEnvironmentState_c, &LAEnvironmentState_m, "LAEnvironmentState", "NSObject", P_LAEnvironmentState, M_LAEnvironmentState, 0},
    {&LAPersistedRight_c, &LAPersistedRight_m, "LAPersistedRight", "LARight", P_LAPersistedRight, M_LAPersistedRight, 0},
    {&LAPrivateKey_c, &LAPrivateKey_m, "LAPrivateKey", "NSObject", P_LAPrivateKey, M_LAPrivateKey, 0},
    {&LAPublicKey_c, &LAPublicKey_m, "LAPublicKey", "NSObject", P_LAPublicKey, M_LAPublicKey, 0},
    {&LARightStore_c, &LARightStore_m, "LARightStore", "NSObject", P_LARightStore, M_LARightStore, 0},
    {&LASecret_c, &LASecret_m, "LASecret", "NSObject", P_LASecret, M_LASecret, 0},
    {&MLCActivationDescriptor_c, &MLCActivationDescriptor_m, "MLCActivationDescriptor", "NSObject", P_MLCActivationDescriptor, M_MLCActivationDescriptor, 0},
    {&MLCLayer_c, &MLCLayer_m, "MLCLayer", "NSObject", P_MLCLayer, M_MLCLayer, 0},
    {&MLCActivationLayer_c, &MLCActivationLayer_m, "MLCActivationLayer", "MLCLayer", P_MLCActivationLayer, M_MLCActivationLayer, 0},
    {&MLCOptimizer_c, &MLCOptimizer_m, "MLCOptimizer", "NSObject", P_MLCOptimizer, M_MLCOptimizer, 0},
    {&MLCAdamOptimizer_c, &MLCAdamOptimizer_m, "MLCAdamOptimizer", "MLCOptimizer", P_MLCAdamOptimizer, M_MLCAdamOptimizer, 0},
    {&MLCAdamWOptimizer_c, &MLCAdamWOptimizer_m, "MLCAdamWOptimizer", "MLCOptimizer", P_MLCAdamWOptimizer, M_MLCAdamWOptimizer, 0},
    {&MLCArithmeticLayer_c, &MLCArithmeticLayer_m, "MLCArithmeticLayer", "MLCLayer", P_MLCArithmeticLayer, M_MLCArithmeticLayer, 0},
    {&MLCBatchNormalizationLayer_c, &MLCBatchNormalizationLayer_m, "MLCBatchNormalizationLayer", "MLCLayer", P_MLCBatchNormalizationLayer, M_MLCBatchNormalizationLayer, 0},
    {&MLCComparisonLayer_c, &MLCComparisonLayer_m, "MLCComparisonLayer", "MLCLayer", P_MLCComparisonLayer, M_MLCComparisonLayer, 0},
    {&MLCConcatenationLayer_c, &MLCConcatenationLayer_m, "MLCConcatenationLayer", "MLCLayer", P_MLCConcatenationLayer, M_MLCConcatenationLayer, 0},
    {&MLCConvolutionDescriptor_c, &MLCConvolutionDescriptor_m, "MLCConvolutionDescriptor", "NSObject", P_MLCConvolutionDescriptor, M_MLCConvolutionDescriptor, 0},
    {&MLCConvolutionLayer_c, &MLCConvolutionLayer_m, "MLCConvolutionLayer", "MLCLayer", P_MLCConvolutionLayer, M_MLCConvolutionLayer, 0},
    {&MLCDevice_c, &MLCDevice_m, "MLCDevice", "NSObject", P_MLCDevice, M_MLCDevice, 0},
    {&MLCDropoutLayer_c, &MLCDropoutLayer_m, "MLCDropoutLayer", "MLCLayer", P_MLCDropoutLayer, M_MLCDropoutLayer, 0},
    {&MLCEmbeddingDescriptor_c, &MLCEmbeddingDescriptor_m, "MLCEmbeddingDescriptor", "NSObject", P_MLCEmbeddingDescriptor, M_MLCEmbeddingDescriptor, 0},
    {&MLCEmbeddingLayer_c, &MLCEmbeddingLayer_m, "MLCEmbeddingLayer", "MLCLayer", P_MLCEmbeddingLayer, M_MLCEmbeddingLayer, 0},
    {&MLCFullyConnectedLayer_c, &MLCFullyConnectedLayer_m, "MLCFullyConnectedLayer", "MLCLayer", P_MLCFullyConnectedLayer, M_MLCFullyConnectedLayer, 0},
    {&MLCGatherLayer_c, &MLCGatherLayer_m, "MLCGatherLayer", "MLCLayer", P_MLCGatherLayer, M_MLCGatherLayer, 0},
    {&MLCGramMatrixLayer_c, &MLCGramMatrixLayer_m, "MLCGramMatrixLayer", "MLCLayer", P_MLCGramMatrixLayer, M_MLCGramMatrixLayer, 0},
    {&MLCGraph_c, &MLCGraph_m, "MLCGraph", "NSObject", P_MLCGraph, M_MLCGraph, 0},
    {&MLCGroupNormalizationLayer_c, &MLCGroupNormalizationLayer_m, "MLCGroupNormalizationLayer", "MLCLayer", P_MLCGroupNormalizationLayer, M_MLCGroupNormalizationLayer, 0},
    {&MLCInferenceGraph_c, &MLCInferenceGraph_m, "MLCInferenceGraph", "MLCGraph", P_MLCInferenceGraph, M_MLCInferenceGraph, 0},
    {&MLCInstanceNormalizationLayer_c, &MLCInstanceNormalizationLayer_m, "MLCInstanceNormalizationLayer", "MLCLayer", P_MLCInstanceNormalizationLayer, M_MLCInstanceNormalizationLayer, 0},
    {&MLCLSTMDescriptor_c, &MLCLSTMDescriptor_m, "MLCLSTMDescriptor", "NSObject", P_MLCLSTMDescriptor, M_MLCLSTMDescriptor, 0},
    {&MLCLSTMLayer_c, &MLCLSTMLayer_m, "MLCLSTMLayer", "MLCLayer", P_MLCLSTMLayer, M_MLCLSTMLayer, 0},
    {&MLCLayerNormalizationLayer_c, &MLCLayerNormalizationLayer_m, "MLCLayerNormalizationLayer", "MLCLayer", P_MLCLayerNormalizationLayer, M_MLCLayerNormalizationLayer, 0},
    {&MLCLossDescriptor_c, &MLCLossDescriptor_m, "MLCLossDescriptor", "NSObject", P_MLCLossDescriptor, M_MLCLossDescriptor, 0},
    {&MLCLossLayer_c, &MLCLossLayer_m, "MLCLossLayer", "MLCLayer", P_MLCLossLayer, M_MLCLossLayer, 0},
    {&MLCMatMulDescriptor_c, &MLCMatMulDescriptor_m, "MLCMatMulDescriptor", "NSObject", P_MLCMatMulDescriptor, M_MLCMatMulDescriptor, 0},
    {&MLCMatMulLayer_c, &MLCMatMulLayer_m, "MLCMatMulLayer", "MLCLayer", P_MLCMatMulLayer, M_MLCMatMulLayer, 0},
    {&MLCMultiheadAttentionDescriptor_c, &MLCMultiheadAttentionDescriptor_m, "MLCMultiheadAttentionDescriptor", "NSObject", P_MLCMultiheadAttentionDescriptor, M_MLCMultiheadAttentionDescriptor, 0},
    {&MLCMultiheadAttentionLayer_c, &MLCMultiheadAttentionLayer_m, "MLCMultiheadAttentionLayer", "MLCLayer", P_MLCMultiheadAttentionLayer, M_MLCMultiheadAttentionLayer, 0},
    {&MLCOptimizerDescriptor_c, &MLCOptimizerDescriptor_m, "MLCOptimizerDescriptor", "NSObject", P_MLCOptimizerDescriptor, M_MLCOptimizerDescriptor, 0},
    {&MLCPaddingLayer_c, &MLCPaddingLayer_m, "MLCPaddingLayer", "MLCLayer", P_MLCPaddingLayer, M_MLCPaddingLayer, 0},
    {&MLCPlatform_c, &MLCPlatform_m, "MLCPlatform", "NSObject", P_MLCPlatform, M_MLCPlatform, 0},
    {&MLCPoolingDescriptor_c, &MLCPoolingDescriptor_m, "MLCPoolingDescriptor", "NSObject", P_MLCPoolingDescriptor, M_MLCPoolingDescriptor, 0},
    {&MLCPoolingLayer_c, &MLCPoolingLayer_m, "MLCPoolingLayer", "MLCLayer", P_MLCPoolingLayer, M_MLCPoolingLayer, 0},
    {&MLCRMSPropOptimizer_c, &MLCRMSPropOptimizer_m, "MLCRMSPropOptimizer", "MLCOptimizer", P_MLCRMSPropOptimizer, M_MLCRMSPropOptimizer, 0},
    {&MLCReductionLayer_c, &MLCReductionLayer_m, "MLCReductionLayer", "MLCLayer", P_MLCReductionLayer, M_MLCReductionLayer, 0},
    {&MLCReshapeLayer_c, &MLCReshapeLayer_m, "MLCReshapeLayer", "MLCLayer", P_MLCReshapeLayer, M_MLCReshapeLayer, 0},
    {&MLCSGDOptimizer_c, &MLCSGDOptimizer_m, "MLCSGDOptimizer", "MLCOptimizer", P_MLCSGDOptimizer, M_MLCSGDOptimizer, 0},
    {&MLCScatterLayer_c, &MLCScatterLayer_m, "MLCScatterLayer", "MLCLayer", P_MLCScatterLayer, M_MLCScatterLayer, 0},
    {&MLCSelectionLayer_c, &MLCSelectionLayer_m, "MLCSelectionLayer", "MLCLayer", P_MLCSelectionLayer, M_MLCSelectionLayer, 0},
    {&MLCSliceLayer_c, &MLCSliceLayer_m, "MLCSliceLayer", "MLCLayer", P_MLCSliceLayer, M_MLCSliceLayer, 0},
    {&MLCSoftmaxLayer_c, &MLCSoftmaxLayer_m, "MLCSoftmaxLayer", "MLCLayer", P_MLCSoftmaxLayer, M_MLCSoftmaxLayer, 0},
    {&MLCSplitLayer_c, &MLCSplitLayer_m, "MLCSplitLayer", "MLCLayer", P_MLCSplitLayer, M_MLCSplitLayer, 0},
    {&MLCTensor_c, &MLCTensor_m, "MLCTensor", "NSObject", P_MLCTensor, M_MLCTensor, 0},
    {&MLCTensorData_c, &MLCTensorData_m, "MLCTensorData", "NSObject", P_MLCTensorData, M_MLCTensorData, 0},
    {&MLCTensorDescriptor_c, &MLCTensorDescriptor_m, "MLCTensorDescriptor", "NSObject", P_MLCTensorDescriptor, M_MLCTensorDescriptor, 0},
    {&MLCTensorOptimizerDeviceData_c, &MLCTensorOptimizerDeviceData_m, "MLCTensorOptimizerDeviceData", "NSObject", P_MLCTensorOptimizerDeviceData, M_MLCTensorOptimizerDeviceData, 0},
    {&MLCTensorParameter_c, &MLCTensorParameter_m, "MLCTensorParameter", "NSObject", P_MLCTensorParameter, M_MLCTensorParameter, 0},
    {&MLCTrainingGraph_c, &MLCTrainingGraph_m, "MLCTrainingGraph", "MLCGraph", P_MLCTrainingGraph, M_MLCTrainingGraph, 0},
    {&MLCTransposeLayer_c, &MLCTransposeLayer_m, "MLCTransposeLayer", "MLCLayer", P_MLCTransposeLayer, M_MLCTransposeLayer, 0},
    {&MLCUpsampleLayer_c, &MLCUpsampleLayer_m, "MLCUpsampleLayer", "MLCLayer", P_MLCUpsampleLayer, M_MLCUpsampleLayer, 0},
    {&MLCYOLOLossDescriptor_c, &MLCYOLOLossDescriptor_m, "MLCYOLOLossDescriptor", "NSObject", P_MLCYOLOLossDescriptor, M_MLCYOLOLossDescriptor, 0},
    {&MLCYOLOLossLayer_c, &MLCYOLOLossLayer_m, "MLCYOLOLossLayer", "MLCLossLayer", P_MLCYOLOLossLayer, M_MLCYOLOLossLayer, 0},
    {&MPSCommandBuffer_c, &MPSCommandBuffer_m, "MPSCommandBuffer", "NSObject", P_MPSCommandBuffer, M_MPSCommandBuffer, 0},
    {&MPSKeyedUnarchiver_c, &MPSKeyedUnarchiver_m, "MPSKeyedUnarchiver", "NSKeyedUnarchiver", P_MPSKeyedUnarchiver, M_MPSKeyedUnarchiver, 0},
    {&MPSMatrix_c, &MPSMatrix_m, "MPSMatrix", "NSObject", P_MPSMatrix, M_MPSMatrix, 0},
    {&MPSMatrixDescriptor_c, &MPSMatrixDescriptor_m, "MPSMatrixDescriptor", "NSObject", P_MPSMatrixDescriptor, M_MPSMatrixDescriptor, 0},
    {&MPSNDArray_c, &MPSNDArray_m, "MPSNDArray", "NSObject", P_MPSNDArray, M_MPSNDArray, 0},
    {&MPSNDArrayDescriptor_c, &MPSNDArrayDescriptor_m, "MPSNDArrayDescriptor", "NSObject", P_MPSNDArrayDescriptor, M_MPSNDArrayDescriptor, 0},
    {&MPSPredicate_c, &MPSPredicate_m, "MPSPredicate", "NSObject", P_MPSPredicate, M_MPSPredicate, 0},
    {&MPSState_c, &MPSState_m, "MPSState", "NSObject", P_MPSState, M_MPSState, 0},
    {&MPSStateResourceList_c, &MPSStateResourceList_m, "MPSStateResourceList", "NSObject", P_MPSStateResourceList, M_MPSStateResourceList, 0},
    {&MPSTemporaryMatrix_c, &MPSTemporaryMatrix_m, "MPSTemporaryMatrix", "MPSMatrix", P_MPSTemporaryMatrix, M_MPSTemporaryMatrix, 0},
    {&MPSTemporaryNDArray_c, &MPSTemporaryNDArray_m, "MPSTemporaryNDArray", "MPSNDArray", P_MPSTemporaryNDArray, M_MPSTemporaryNDArray, 0},
    {&MPSVector_c, &MPSVector_m, "MPSVector", "NSObject", P_MPSVector, M_MPSVector, 0},
    {&MPSTemporaryVector_c, &MPSTemporaryVector_m, "MPSTemporaryVector", "MPSVector", P_MPSTemporaryVector, M_MPSTemporaryVector, 0},
    {&MPSVectorDescriptor_c, &MPSVectorDescriptor_m, "MPSVectorDescriptor", "NSObject", P_MPSVectorDescriptor, M_MPSVectorDescriptor, 0},
    {&MPSMatrixBinaryKernel_c, &MPSMatrixBinaryKernel_m, "MPSMatrixBinaryKernel", "MPSKernel", P_MPSMatrixBinaryKernel, M_MPSMatrixBinaryKernel, 0},
    {&MPSMatrixCopy_c, &MPSMatrixCopy_m, "MPSMatrixCopy", "MPSKernel", P_MPSMatrixCopy, M_MPSMatrixCopy, 0},
    {&MPSMatrixCopyDescriptor_c, &MPSMatrixCopyDescriptor_m, "MPSMatrixCopyDescriptor", "NSObject", P_MPSMatrixCopyDescriptor, M_MPSMatrixCopyDescriptor, 0},
    {&MPSMatrixUnaryKernel_c, &MPSMatrixUnaryKernel_m, "MPSMatrixUnaryKernel", "MPSKernel", P_MPSMatrixUnaryKernel, M_MPSMatrixUnaryKernel, 0},
    {&MPSMatrixDecompositionCholesky_c, &MPSMatrixDecompositionCholesky_m, "MPSMatrixDecompositionCholesky", "MPSMatrixUnaryKernel", P_MPSMatrixDecompositionCholesky, M_MPSMatrixDecompositionCholesky, 0},
    {&MPSMatrixDecompositionLU_c, &MPSMatrixDecompositionLU_m, "MPSMatrixDecompositionLU", "MPSMatrixUnaryKernel", P_MPSMatrixDecompositionLU, M_MPSMatrixDecompositionLU, 0},
    {&MPSMatrixFindTopK_c, &MPSMatrixFindTopK_m, "MPSMatrixFindTopK", "MPSMatrixUnaryKernel", P_MPSMatrixFindTopK, M_MPSMatrixFindTopK, 0},
    {&MPSMatrixSoftMax_c, &MPSMatrixSoftMax_m, "MPSMatrixSoftMax", "MPSMatrixUnaryKernel", P_MPSMatrixSoftMax, M_MPSMatrixSoftMax, 0},
    {&MPSMatrixLogSoftMax_c, &MPSMatrixLogSoftMax_m, "MPSMatrixLogSoftMax", "MPSMatrixSoftMax", P_MPSMatrixLogSoftMax, M_MPSMatrixLogSoftMax, 0},
    {&MPSMatrixSoftMaxGradient_c, &MPSMatrixSoftMaxGradient_m, "MPSMatrixSoftMaxGradient", "MPSMatrixBinaryKernel", P_MPSMatrixSoftMaxGradient, M_MPSMatrixSoftMaxGradient, 0},
    {&MPSMatrixLogSoftMaxGradient_c, &MPSMatrixLogSoftMaxGradient_m, "MPSMatrixLogSoftMaxGradient", "MPSMatrixSoftMaxGradient", P_MPSMatrixLogSoftMaxGradient, M_MPSMatrixLogSoftMaxGradient, 0},
    {&MPSMatrixMultiplication_c, &MPSMatrixMultiplication_m, "MPSMatrixMultiplication", "MPSKernel", P_MPSMatrixMultiplication, M_MPSMatrixMultiplication, 0},
    {&MPSMatrixRandom_c, &MPSMatrixRandom_m, "MPSMatrixRandom", "MPSKernel", P_MPSMatrixRandom, M_MPSMatrixRandom, 0},
    {&MPSMatrixRandomDistributionDescriptor_c, &MPSMatrixRandomDistributionDescriptor_m, "MPSMatrixRandomDistributionDescriptor", "NSObject", P_MPSMatrixRandomDistributionDescriptor, M_MPSMatrixRandomDistributionDescriptor, 0},
    {&MPSMatrixRandomMTGP32_c, &MPSMatrixRandomMTGP32_m, "MPSMatrixRandomMTGP32", "MPSMatrixRandom", P_MPSMatrixRandomMTGP32, M_MPSMatrixRandomMTGP32, 0},
    {&MPSMatrixRandomPhilox_c, &MPSMatrixRandomPhilox_m, "MPSMatrixRandomPhilox", "MPSMatrixRandom", P_MPSMatrixRandomPhilox, M_MPSMatrixRandomPhilox, 0},
    {&MPSMatrixSolveCholesky_c, &MPSMatrixSolveCholesky_m, "MPSMatrixSolveCholesky", "MPSMatrixBinaryKernel", P_MPSMatrixSolveCholesky, M_MPSMatrixSolveCholesky, 0},
    {&MPSMatrixSolveLU_c, &MPSMatrixSolveLU_m, "MPSMatrixSolveLU", "MPSMatrixBinaryKernel", P_MPSMatrixSolveLU, M_MPSMatrixSolveLU, 0},
    {&MPSMatrixSolveTriangular_c, &MPSMatrixSolveTriangular_m, "MPSMatrixSolveTriangular", "MPSMatrixBinaryKernel", P_MPSMatrixSolveTriangular, M_MPSMatrixSolveTriangular, 0},
    {&MPSMatrixVectorMultiplication_c, &MPSMatrixVectorMultiplication_m, "MPSMatrixVectorMultiplication", "MPSMatrixBinaryKernel", P_MPSMatrixVectorMultiplication, M_MPSMatrixVectorMultiplication, 0},
    {&MEAddressAnnotation_c, &MEAddressAnnotation_m, "MEAddressAnnotation", "NSObject", P_MEAddressAnnotation, M_MEAddressAnnotation, 0},
    {&MEComposeContext_c, &MEComposeContext_m, "MEComposeContext", "NSObject", P_MEComposeContext, M_MEComposeContext, 0},
    {&MEComposeSession_c, &MEComposeSession_m, "MEComposeSession", "NSObject", P_MEComposeSession, M_MEComposeSession, 0},
    {&MEDecodedMessage_c, &MEDecodedMessage_m, "MEDecodedMessage", "NSObject", P_MEDecodedMessage, M_MEDecodedMessage, 0},
    {&MEDecodedMessageBanner_c, &MEDecodedMessageBanner_m, "MEDecodedMessageBanner", "NSObject", P_MEDecodedMessageBanner, M_MEDecodedMessageBanner, 0},
    {&MEEmailAddress_c, &MEEmailAddress_m, "MEEmailAddress", "NSObject", P_MEEmailAddress, M_MEEmailAddress, 0},
    {&MEEncodedOutgoingMessage_c, &MEEncodedOutgoingMessage_m, "MEEncodedOutgoingMessage", "NSObject", P_MEEncodedOutgoingMessage, M_MEEncodedOutgoingMessage, 0},
    {&MEExtensionManager_c, &MEExtensionManager_m, "MEExtensionManager", "NSObject", P_MEExtensionManager, M_MEExtensionManager, 0},
    {&MEExtensionViewController_c, &MEExtensionViewController_m, "MEExtensionViewController", "NSViewController", P_MEExtensionViewController, M_MEExtensionViewController, 0},
    {&MEMessage_c, &MEMessage_m, "MEMessage", "NSObject", P_MEMessage, M_MEMessage, 0},
    {&MEMessageAction_c, &MEMessageAction_m, "MEMessageAction", "NSObject", P_MEMessageAction, M_MEMessageAction, 0},
    {&MEMessageActionDecision_c, &MEMessageActionDecision_m, "MEMessageActionDecision", "NSObject", P_MEMessageActionDecision, M_MEMessageActionDecision, 0},
    {&MEMessageEncodingResult_c, &MEMessageEncodingResult_m, "MEMessageEncodingResult", "NSObject", P_MEMessageEncodingResult, M_MEMessageEncodingResult, 0},
    {&MEMessageSecurityInformation_c, &MEMessageSecurityInformation_m, "MEMessageSecurityInformation", "NSObject", P_MEMessageSecurityInformation, M_MEMessageSecurityInformation, 0},
    {&MEMessageSigner_c, &MEMessageSigner_m, "MEMessageSigner", "NSObject", P_MEMessageSigner, M_MEMessageSigner, 0},
    {&MEOutgoingMessageEncodingStatus_c, &MEOutgoingMessageEncodingStatus_m, "MEOutgoingMessageEncodingStatus", "NSObject", P_MEOutgoingMessageEncodingStatus, M_MEOutgoingMessageEncodingStatus, 0},
    {&MKAddress_c, &MKAddress_m, "MKAddress", "NSObject", P_MKAddress, M_MKAddress, 0},
    {&MKAddressFilter_c, &MKAddressFilter_m, "MKAddressFilter", "NSObject", P_MKAddressFilter, M_MKAddressFilter, 0},
    {&MKAddressRepresentations_c, &MKAddressRepresentations_m, "MKAddressRepresentations", "NSObject", P_MKAddressRepresentations, M_MKAddressRepresentations, 0},
    {&MKClusterAnnotation_c, &MKClusterAnnotation_m, "MKClusterAnnotation", "NSObject", P_MKClusterAnnotation, M_MKClusterAnnotation, 0},
    {&MKDirectionsResponse_c, &MKDirectionsResponse_m, "MKDirectionsResponse", "NSObject", P_MKDirectionsResponse, M_MKDirectionsResponse, 0},
    {&MKETAResponse_c, &MKETAResponse_m, "MKETAResponse", "NSObject", P_MKETAResponse, M_MKETAResponse, 0},
    {&MKGeoJSONDecoder_c, &MKGeoJSONDecoder_m, "MKGeoJSONDecoder", "NSObject", P_MKGeoJSONDecoder, M_MKGeoJSONDecoder, 0},
    {&MKGeoJSONFeature_c, &MKGeoJSONFeature_m, "MKGeoJSONFeature", "NSObject", P_MKGeoJSONFeature, M_MKGeoJSONFeature, 0},
    {&MKGeocodingRequest_c, &MKGeocodingRequest_m, "MKGeocodingRequest", "NSObject", P_MKGeocodingRequest, M_MKGeocodingRequest, 0},
    {&MKGradientPolylineRenderer_c, &MKGradientPolylineRenderer_m, "MKGradientPolylineRenderer", "MKPolylineRenderer", P_MKGradientPolylineRenderer, M_MKGradientPolylineRenderer, 0},
    {&MKHybridMapConfiguration_c, &MKHybridMapConfiguration_m, "MKHybridMapConfiguration", "MKMapConfiguration", P_MKHybridMapConfiguration, M_MKHybridMapConfiguration, 0},
    {&MKImageryMapConfiguration_c, &MKImageryMapConfiguration_m, "MKImageryMapConfiguration", "MKMapConfiguration", P_MKImageryMapConfiguration, M_MKImageryMapConfiguration, 0},
    {&MKLocalSearchCompletion_c, &MKLocalSearchCompletion_m, "MKLocalSearchCompletion", "NSObject", P_MKLocalSearchCompletion, M_MKLocalSearchCompletion, 0},
    {&MKLocalSearchResponse_c, &MKLocalSearchResponse_m, "MKLocalSearchResponse", "NSObject", P_MKLocalSearchResponse, M_MKLocalSearchResponse, 0},
    {&MKLookAroundScene_c, &MKLookAroundScene_m, "MKLookAroundScene", "NSObject", P_MKLookAroundScene, M_MKLookAroundScene, 0},
    {&MKLookAroundSceneRequest_c, &MKLookAroundSceneRequest_m, "MKLookAroundSceneRequest", "NSObject", P_MKLookAroundSceneRequest, M_MKLookAroundSceneRequest, 0},
    {&MKLookAroundSnapshot_c, &MKLookAroundSnapshot_m, "MKLookAroundSnapshot", "NSObject", P_MKLookAroundSnapshot, M_MKLookAroundSnapshot, 0},
    {&MKLookAroundSnapshotOptions_c, &MKLookAroundSnapshotOptions_m, "MKLookAroundSnapshotOptions", "NSObject", P_MKLookAroundSnapshotOptions, M_MKLookAroundSnapshotOptions, 0},
    {&MKLookAroundSnapshotter_c, &MKLookAroundSnapshotter_m, "MKLookAroundSnapshotter", "NSObject", P_MKLookAroundSnapshotter, M_MKLookAroundSnapshotter, 0},
    {&MKLookAroundViewController_c, &MKLookAroundViewController_m, "MKLookAroundViewController", "NSViewController", P_MKLookAroundViewController, M_MKLookAroundViewController, 0},
    {&MKMapCameraBoundary_c, &MKMapCameraBoundary_m, "MKMapCameraBoundary", "NSObject", P_MKMapCameraBoundary, M_MKMapCameraBoundary, 0},
    {&MKMapItemAnnotation_c, &MKMapItemAnnotation_m, "MKMapItemAnnotation", "NSObject", P_MKMapItemAnnotation, M_MKMapItemAnnotation, 0},
    {&MKMapItemDetailSelectionAccessoryPresentationStyle_c, &MKMapItemDetailSelectionAccessoryPresentationStyle_m, "MKMapItemDetailSelectionAccessoryPresentationStyle", "NSObject", P_MKMapItemDetailSelectionAccessoryPresentationStyle, M_MKMapItemDetailSelectionAccessoryPresentationStyle, 0},
    {&MKMapItemDetailViewController_c, &MKMapItemDetailViewController_m, "MKMapItemDetailViewController", "NSViewController", P_MKMapItemDetailViewController, M_MKMapItemDetailViewController, 0},
    {&MKMapItemIdentifier_c, &MKMapItemIdentifier_m, "MKMapItemIdentifier", "NSObject", P_MKMapItemIdentifier, M_MKMapItemIdentifier, 0},
    {&MKMapItemRequest_c, &MKMapItemRequest_m, "MKMapItemRequest", "NSObject", P_MKMapItemRequest, M_MKMapItemRequest, 0},
    {&MKMapSnapshot_c, &MKMapSnapshot_m, "MKMapSnapshot", "NSObject", P_MKMapSnapshot, M_MKMapSnapshot, 0},
    {&MKMultiPolygon_c, &MKMultiPolygon_m, "MKMultiPolygon", "MKShape", P_MKMultiPolygon, M_MKMultiPolygon, 0},
    {&MKMultiPolygonRenderer_c, &MKMultiPolygonRenderer_m, "MKMultiPolygonRenderer", "MKOverlayPathRenderer", P_MKMultiPolygonRenderer, M_MKMultiPolygonRenderer, 0},
    {&MKMultiPolyline_c, &MKMultiPolyline_m, "MKMultiPolyline", "MKShape", P_MKMultiPolyline, M_MKMultiPolyline, 0},
    {&MKMultiPolylineRenderer_c, &MKMultiPolylineRenderer_m, "MKMultiPolylineRenderer", "MKOverlayPathRenderer", P_MKMultiPolylineRenderer, M_MKMultiPolylineRenderer, 0},
    {&MKPitchControl_c, &MKPitchControl_m, "MKPitchControl", "NSView", P_MKPitchControl, M_MKPitchControl, 0},
    {&MKReverseGeocodingRequest_c, &MKReverseGeocodingRequest_m, "MKReverseGeocodingRequest", "NSObject", P_MKReverseGeocodingRequest, M_MKReverseGeocodingRequest, 0},
    {&MKRoute_c, &MKRoute_m, "MKRoute", "NSObject", P_MKRoute, M_MKRoute, 0},
    {&MKRouteStep_c, &MKRouteStep_m, "MKRouteStep", "NSObject", P_MKRouteStep, M_MKRouteStep, 0},
    {&MKSelectionAccessory_c, &MKSelectionAccessory_m, "MKSelectionAccessory", "NSObject", P_MKSelectionAccessory, M_MKSelectionAccessory, 0},
    {&MKTileOverlay_c, &MKTileOverlay_m, "MKTileOverlay", "NSObject", P_MKTileOverlay, M_MKTileOverlay, 0},
    {&MKTileOverlayRenderer_c, &MKTileOverlayRenderer_m, "MKTileOverlayRenderer", "MKOverlayRenderer", P_MKTileOverlayRenderer, M_MKTileOverlayRenderer, 0},
    {&MKUserLocationView_c, &MKUserLocationView_m, "MKUserLocationView", "MKAnnotationView", P_MKUserLocationView, M_MKUserLocationView, 0},
    {&MKZoomControl_c, &MKZoomControl_m, "MKZoomControl", "NSView", P_MKZoomControl, M_MKZoomControl, 0},
    {&MTLFXFrameInterpolatorDescriptor_c, &MTLFXFrameInterpolatorDescriptor_m, "MTLFXFrameInterpolatorDescriptor", "NSObject", P_MTLFXFrameInterpolatorDescriptor, M_MTLFXFrameInterpolatorDescriptor, 0},
    {&MTLFXTemporalDenoisedScalerDescriptor_c, &MTLFXTemporalDenoisedScalerDescriptor_m, "MTLFXTemporalDenoisedScalerDescriptor", "NSObject", P_MTLFXTemporalDenoisedScalerDescriptor, M_MTLFXTemporalDenoisedScalerDescriptor, 0},
    {&MTKMesh_c, &MTKMesh_m, "MTKMesh", "NSObject", P_MTKMesh, M_MTKMesh, 0},
    {&MTKMeshBuffer_c, &MTKMeshBuffer_m, "MTKMeshBuffer", "NSObject", P_MTKMeshBuffer, M_MTKMeshBuffer, 0},
    {&MTKMeshBufferAllocator_c, &MTKMeshBufferAllocator_m, "MTKMeshBufferAllocator", "NSObject", P_MTKMeshBufferAllocator, M_MTKMeshBufferAllocator, 0},
    {&MTKSubmesh_c, &MTKSubmesh_m, "MTKSubmesh", "NSObject", P_MTKSubmesh, M_MTKSubmesh, 0},
    {&MPSGraphObject_c, &MPSGraphObject_m, "MPSGraphObject", "NSObject", P_MPSGraphObject, M_MPSGraphObject, 0},
    {&MPSGraph_c, &MPSGraph_m, "MPSGraph", "MPSGraphObject", P_MPSGraph, M_MPSGraph, 0},
    {&MPSGraphCompilationDescriptor_c, &MPSGraphCompilationDescriptor_m, "MPSGraphCompilationDescriptor", "MPSGraphObject", P_MPSGraphCompilationDescriptor, M_MPSGraphCompilationDescriptor, 0},
    {&MPSGraphConvolution2DOpDescriptor_c, &MPSGraphConvolution2DOpDescriptor_m, "MPSGraphConvolution2DOpDescriptor", "MPSGraphObject", P_MPSGraphConvolution2DOpDescriptor, M_MPSGraphConvolution2DOpDescriptor, 0},
    {&MPSGraphConvolution3DOpDescriptor_c, &MPSGraphConvolution3DOpDescriptor_m, "MPSGraphConvolution3DOpDescriptor", "MPSGraphObject", P_MPSGraphConvolution3DOpDescriptor, M_MPSGraphConvolution3DOpDescriptor, 0},
    {&MPSGraphCreateSparseOpDescriptor_c, &MPSGraphCreateSparseOpDescriptor_m, "MPSGraphCreateSparseOpDescriptor", "MPSGraphObject", P_MPSGraphCreateSparseOpDescriptor, M_MPSGraphCreateSparseOpDescriptor, 0},
    {&MPSGraphDepthwiseConvolution2DOpDescriptor_c, &MPSGraphDepthwiseConvolution2DOpDescriptor_m, "MPSGraphDepthwiseConvolution2DOpDescriptor", "MPSGraphObject", P_MPSGraphDepthwiseConvolution2DOpDescriptor, M_MPSGraphDepthwiseConvolution2DOpDescriptor, 0},
    {&MPSGraphDepthwiseConvolution3DOpDescriptor_c, &MPSGraphDepthwiseConvolution3DOpDescriptor_m, "MPSGraphDepthwiseConvolution3DOpDescriptor", "MPSGraphObject", P_MPSGraphDepthwiseConvolution3DOpDescriptor, M_MPSGraphDepthwiseConvolution3DOpDescriptor, 0},
    {&MPSGraphDevice_c, &MPSGraphDevice_m, "MPSGraphDevice", "MPSGraphObject", P_MPSGraphDevice, M_MPSGraphDevice, 0},
    {&MPSGraphExecutable_c, &MPSGraphExecutable_m, "MPSGraphExecutable", "MPSGraphObject", P_MPSGraphExecutable, M_MPSGraphExecutable, 0},
    {&MPSGraphExecutableExecutionDescriptor_c, &MPSGraphExecutableExecutionDescriptor_m, "MPSGraphExecutableExecutionDescriptor", "MPSGraphObject", P_MPSGraphExecutableExecutionDescriptor, M_MPSGraphExecutableExecutionDescriptor, 0},
    {&MPSGraphExecutableSerializationDescriptor_c, &MPSGraphExecutableSerializationDescriptor_m, "MPSGraphExecutableSerializationDescriptor", "MPSGraphObject", P_MPSGraphExecutableSerializationDescriptor, M_MPSGraphExecutableSerializationDescriptor, 0},
    {&MPSGraphExecutionDescriptor_c, &MPSGraphExecutionDescriptor_m, "MPSGraphExecutionDescriptor", "MPSGraphObject", P_MPSGraphExecutionDescriptor, M_MPSGraphExecutionDescriptor, 0},
    {&MPSGraphFFTDescriptor_c, &MPSGraphFFTDescriptor_m, "MPSGraphFFTDescriptor", "MPSGraphObject", P_MPSGraphFFTDescriptor, M_MPSGraphFFTDescriptor, 0},
    {&MPSGraphGRUDescriptor_c, &MPSGraphGRUDescriptor_m, "MPSGraphGRUDescriptor", "MPSGraphObject", P_MPSGraphGRUDescriptor, M_MPSGraphGRUDescriptor, 0},
    {&MPSGraphImToColOpDescriptor_c, &MPSGraphImToColOpDescriptor_m, "MPSGraphImToColOpDescriptor", "MPSGraphObject", P_MPSGraphImToColOpDescriptor, M_MPSGraphImToColOpDescriptor, 0},
    {&MPSGraphLSTMDescriptor_c, &MPSGraphLSTMDescriptor_m, "MPSGraphLSTMDescriptor", "MPSGraphObject", P_MPSGraphLSTMDescriptor, M_MPSGraphLSTMDescriptor, 0},
    {&MPSGraphOperation_c, &MPSGraphOperation_m, "MPSGraphOperation", "MPSGraphObject", P_MPSGraphOperation, M_MPSGraphOperation, 0},
    {&MPSGraphPooling2DOpDescriptor_c, &MPSGraphPooling2DOpDescriptor_m, "MPSGraphPooling2DOpDescriptor", "MPSGraphObject", P_MPSGraphPooling2DOpDescriptor, M_MPSGraphPooling2DOpDescriptor, 0},
    {&MPSGraphPooling4DOpDescriptor_c, &MPSGraphPooling4DOpDescriptor_m, "MPSGraphPooling4DOpDescriptor", "MPSGraphObject", P_MPSGraphPooling4DOpDescriptor, M_MPSGraphPooling4DOpDescriptor, 0},
    {&MPSGraphRandomOpDescriptor_c, &MPSGraphRandomOpDescriptor_m, "MPSGraphRandomOpDescriptor", "MPSGraphObject", P_MPSGraphRandomOpDescriptor, M_MPSGraphRandomOpDescriptor, 0},
    {&MPSGraphSDPADescriptor_c, &MPSGraphSDPADescriptor_m, "MPSGraphSDPADescriptor", "MPSGraphObject", P_MPSGraphSDPADescriptor, M_MPSGraphSDPADescriptor, 0},
    {&MPSGraphType_c, &MPSGraphType_m, "MPSGraphType", "MPSGraphObject", P_MPSGraphType, M_MPSGraphType, 0},
    {&MPSGraphShapedType_c, &MPSGraphShapedType_m, "MPSGraphShapedType", "MPSGraphType", P_MPSGraphShapedType, M_MPSGraphShapedType, 0},
    {&MPSGraphSingleGateRNNDescriptor_c, &MPSGraphSingleGateRNNDescriptor_m, "MPSGraphSingleGateRNNDescriptor", "MPSGraphObject", P_MPSGraphSingleGateRNNDescriptor, M_MPSGraphSingleGateRNNDescriptor, 0},
    {&MPSGraphStencilOpDescriptor_c, &MPSGraphStencilOpDescriptor_m, "MPSGraphStencilOpDescriptor", "MPSGraphObject", P_MPSGraphStencilOpDescriptor, M_MPSGraphStencilOpDescriptor, 0},
    {&MPSGraphTensor_c, &MPSGraphTensor_m, "MPSGraphTensor", "MPSGraphObject", P_MPSGraphTensor, M_MPSGraphTensor, 0},
    {&MPSGraphTensorData_c, &MPSGraphTensorData_m, "MPSGraphTensorData", "MPSGraphObject", P_MPSGraphTensorData, M_MPSGraphTensorData, 0},
    {&MPSGraphVariableOp_c, &MPSGraphVariableOp_m, "MPSGraphVariableOp", "MPSGraphOperation", P_MPSGraphVariableOp, M_MPSGraphVariableOp, 0},
    {&MXMetric_c, &MXMetric_m, "MXMetric", "NSObject", P_MXMetric, M_MXMetric, 0},
    {&MXAnimationMetric_c, &MXAnimationMetric_m, "MXAnimationMetric", "MXMetric", P_MXAnimationMetric, M_MXAnimationMetric, 0},
    {&MXAppExitMetric_c, &MXAppExitMetric_m, "MXAppExitMetric", "MXMetric", P_MXAppExitMetric, M_MXAppExitMetric, 0},
    {&MXAppLaunchDiagnostic_c, &MXAppLaunchDiagnostic_m, "MXAppLaunchDiagnostic", "MXDiagnostic", P_MXAppLaunchDiagnostic, M_MXAppLaunchDiagnostic, 0},
    {&MXAppLaunchMetric_c, &MXAppLaunchMetric_m, "MXAppLaunchMetric", "MXMetric", P_MXAppLaunchMetric, M_MXAppLaunchMetric, 0},
    {&MXAppResponsivenessMetric_c, &MXAppResponsivenessMetric_m, "MXAppResponsivenessMetric", "MXMetric", P_MXAppResponsivenessMetric, M_MXAppResponsivenessMetric, 0},
    {&MXAppRunTimeMetric_c, &MXAppRunTimeMetric_m, "MXAppRunTimeMetric", "MXMetric", P_MXAppRunTimeMetric, M_MXAppRunTimeMetric, 0},
    {&MXAverage_c, &MXAverage_m, "MXAverage", "NSObject", P_MXAverage, M_MXAverage, 0},
    {&MXBackgroundExitData_c, &MXBackgroundExitData_m, "MXBackgroundExitData", "NSObject", P_MXBackgroundExitData, M_MXBackgroundExitData, 0},
    {&MXCPUMetric_c, &MXCPUMetric_m, "MXCPUMetric", "MXMetric", P_MXCPUMetric, M_MXCPUMetric, 0},
    {&MXCallStackTree_c, &MXCallStackTree_m, "MXCallStackTree", "NSObject", P_MXCallStackTree, M_MXCallStackTree, 0},
    {&MXCellularConditionMetric_c, &MXCellularConditionMetric_m, "MXCellularConditionMetric", "MXMetric", P_MXCellularConditionMetric, M_MXCellularConditionMetric, 0},
    {&MXCrashDiagnosticObjectiveCExceptionReason_c, &MXCrashDiagnosticObjectiveCExceptionReason_m, "MXCrashDiagnosticObjectiveCExceptionReason", "NSObject", P_MXCrashDiagnosticObjectiveCExceptionReason, M_MXCrashDiagnosticObjectiveCExceptionReason, 0},
    {&MXDiskIOMetric_c, &MXDiskIOMetric_m, "MXDiskIOMetric", "MXMetric", P_MXDiskIOMetric, M_MXDiskIOMetric, 0},
    {&MXDiskSpaceUsageMetric_c, &MXDiskSpaceUsageMetric_m, "MXDiskSpaceUsageMetric", "MXMetric", P_MXDiskSpaceUsageMetric, M_MXDiskSpaceUsageMetric, 0},
    {&MXDisplayMetric_c, &MXDisplayMetric_m, "MXDisplayMetric", "MXMetric", P_MXDisplayMetric, M_MXDisplayMetric, 0},
    {&MXForegroundExitData_c, &MXForegroundExitData_m, "MXForegroundExitData", "NSObject", P_MXForegroundExitData, M_MXForegroundExitData, 0},
    {&MXGPUMetric_c, &MXGPUMetric_m, "MXGPUMetric", "MXMetric", P_MXGPUMetric, M_MXGPUMetric, 0},
    {&MXHistogram_c, &MXHistogram_m, "MXHistogram", "NSObject", P_MXHistogram, M_MXHistogram, 0},
    {&MXLocationActivityMetric_c, &MXLocationActivityMetric_m, "MXLocationActivityMetric", "MXMetric", P_MXLocationActivityMetric, M_MXLocationActivityMetric, 0},
    {&MXMemoryMetric_c, &MXMemoryMetric_m, "MXMemoryMetric", "MXMetric", P_MXMemoryMetric, M_MXMemoryMetric, 0},
    {&MXMetaData_c, &MXMetaData_m, "MXMetaData", "NSObject", P_MXMetaData, M_MXMetaData, 0},
    {&MXNetworkTransferMetric_c, &MXNetworkTransferMetric_m, "MXNetworkTransferMetric", "MXMetric", P_MXNetworkTransferMetric, M_MXNetworkTransferMetric, 0},
    {&MXSignpostIntervalData_c, &MXSignpostIntervalData_m, "MXSignpostIntervalData", "NSObject", P_MXSignpostIntervalData, M_MXSignpostIntervalData, 0},
    {&MXSignpostMetric_c, &MXSignpostMetric_m, "MXSignpostMetric", "MXMetric", P_MXSignpostMetric, M_MXSignpostMetric, 0},
    {&MXSignpostRecord_c, &MXSignpostRecord_m, "MXSignpostRecord", "NSObject", P_MXSignpostRecord, M_MXSignpostRecord, 0},
    {&MXUnitAveragePixelLuminance_c, &MXUnitAveragePixelLuminance_m, "MXUnitAveragePixelLuminance", "NSDimension", P_MXUnitAveragePixelLuminance, M_MXUnitAveragePixelLuminance, 0},
    {&MXUnitSignalBars_c, &MXUnitSignalBars_m, "MXUnitSignalBars", "NSDimension", P_MXUnitSignalBars, M_MXUnitSignalBars, 0},
    {&MDLAnimatedValue_c, &MDLAnimatedValue_m, "MDLAnimatedValue", "NSObject", P_MDLAnimatedValue, M_MDLAnimatedValue, 0},
    {&MDLAnimatedMatrix4x4_c, &MDLAnimatedMatrix4x4_m, "MDLAnimatedMatrix4x4", "MDLAnimatedValue", P_MDLAnimatedMatrix4x4, M_MDLAnimatedMatrix4x4, 0},
    {&MDLAnimatedQuaternion_c, &MDLAnimatedQuaternion_m, "MDLAnimatedQuaternion", "MDLAnimatedValue", P_MDLAnimatedQuaternion, M_MDLAnimatedQuaternion, 0},
    {&MDLAnimatedQuaternionArray_c, &MDLAnimatedQuaternionArray_m, "MDLAnimatedQuaternionArray", "MDLAnimatedValue", P_MDLAnimatedQuaternionArray, M_MDLAnimatedQuaternionArray, 0},
    {&MDLAnimatedScalar_c, &MDLAnimatedScalar_m, "MDLAnimatedScalar", "MDLAnimatedValue", P_MDLAnimatedScalar, M_MDLAnimatedScalar, 0},
    {&MDLAnimatedScalarArray_c, &MDLAnimatedScalarArray_m, "MDLAnimatedScalarArray", "MDLAnimatedValue", P_MDLAnimatedScalarArray, M_MDLAnimatedScalarArray, 0},
    {&MDLAnimatedVector2_c, &MDLAnimatedVector2_m, "MDLAnimatedVector2", "MDLAnimatedValue", P_MDLAnimatedVector2, M_MDLAnimatedVector2, 0},
    {&MDLAnimatedVector3_c, &MDLAnimatedVector3_m, "MDLAnimatedVector3", "MDLAnimatedValue", P_MDLAnimatedVector3, M_MDLAnimatedVector3, 0},
    {&MDLAnimatedVector3Array_c, &MDLAnimatedVector3Array_m, "MDLAnimatedVector3Array", "MDLAnimatedValue", P_MDLAnimatedVector3Array, M_MDLAnimatedVector3Array, 0},
    {&MDLAnimatedVector4_c, &MDLAnimatedVector4_m, "MDLAnimatedVector4", "MDLAnimatedValue", P_MDLAnimatedVector4, M_MDLAnimatedVector4, 0},
    {&MDLAnimationBindComponent_c, &MDLAnimationBindComponent_m, "MDLAnimationBindComponent", "NSObject", P_MDLAnimationBindComponent, M_MDLAnimationBindComponent, 0},
    {&MDLLight_c, &MDLLight_m, "MDLLight", "MDLObject", P_MDLLight, M_MDLLight, 0},
    {&MDLPhysicallyPlausibleLight_c, &MDLPhysicallyPlausibleLight_m, "MDLPhysicallyPlausibleLight", "MDLLight", P_MDLPhysicallyPlausibleLight, M_MDLPhysicallyPlausibleLight, 0},
    {&MDLAreaLight_c, &MDLAreaLight_m, "MDLAreaLight", "MDLPhysicallyPlausibleLight", P_MDLAreaLight, M_MDLAreaLight, 0},
    {&MDLBundleAssetResolver_c, &MDLBundleAssetResolver_m, "MDLBundleAssetResolver", "NSObject", P_MDLBundleAssetResolver, M_MDLBundleAssetResolver, 0},
    {&MDLCamera_c, &MDLCamera_m, "MDLCamera", "MDLObject", P_MDLCamera, M_MDLCamera, 0},
    {&MDLTexture_c, &MDLTexture_m, "MDLTexture", "NSObject", P_MDLTexture, M_MDLTexture, 0},
    {&MDLCheckerboardTexture_c, &MDLCheckerboardTexture_m, "MDLCheckerboardTexture", "MDLTexture", P_MDLCheckerboardTexture, M_MDLCheckerboardTexture, 0},
    {&MDLColorSwatchTexture_c, &MDLColorSwatchTexture_m, "MDLColorSwatchTexture", "MDLTexture", P_MDLColorSwatchTexture, M_MDLColorSwatchTexture, 0},
    {&MDLLightProbe_c, &MDLLightProbe_m, "MDLLightProbe", "MDLLight", P_MDLLightProbe, M_MDLLightProbe, 0},
    {&MDLMaterial_c, &MDLMaterial_m, "MDLMaterial", "NSObject", P_MDLMaterial, M_MDLMaterial, 0},
    {&MDLMaterialProperty_c, &MDLMaterialProperty_m, "MDLMaterialProperty", "NSObject", P_MDLMaterialProperty, M_MDLMaterialProperty, 0},
    {&MDLMaterialPropertyConnection_c, &MDLMaterialPropertyConnection_m, "MDLMaterialPropertyConnection", "NSObject", P_MDLMaterialPropertyConnection, M_MDLMaterialPropertyConnection, 0},
    {&MDLMaterialPropertyNode_c, &MDLMaterialPropertyNode_m, "MDLMaterialPropertyNode", "NSObject", P_MDLMaterialPropertyNode, M_MDLMaterialPropertyNode, 0},
    {&MDLMaterialPropertyGraph_c, &MDLMaterialPropertyGraph_m, "MDLMaterialPropertyGraph", "MDLMaterialPropertyNode", P_MDLMaterialPropertyGraph, M_MDLMaterialPropertyGraph, 0},
    {&MDLMatrix4x4Array_c, &MDLMatrix4x4Array_m, "MDLMatrix4x4Array", "NSObject", P_MDLMatrix4x4Array, M_MDLMatrix4x4Array, 0},
    {&MDLMeshBufferData_c, &MDLMeshBufferData_m, "MDLMeshBufferData", "NSObject", P_MDLMeshBufferData, M_MDLMeshBufferData, 0},
    {&MDLMeshBufferDataAllocator_c, &MDLMeshBufferDataAllocator_m, "MDLMeshBufferDataAllocator", "NSObject", P_MDLMeshBufferDataAllocator, M_MDLMeshBufferDataAllocator, 0},
    {&MDLMeshBufferMap_c, &MDLMeshBufferMap_m, "MDLMeshBufferMap", "NSObject", P_MDLMeshBufferMap, M_MDLMeshBufferMap, 0},
    {&MDLMeshBufferZoneDefault_c, &MDLMeshBufferZoneDefault_m, "MDLMeshBufferZoneDefault", "NSObject", P_MDLMeshBufferZoneDefault, M_MDLMeshBufferZoneDefault, 0},
    {&MDLNoiseTexture_c, &MDLNoiseTexture_m, "MDLNoiseTexture", "MDLTexture", P_MDLNoiseTexture, M_MDLNoiseTexture, 0},
    {&MDLNormalMapTexture_c, &MDLNormalMapTexture_m, "MDLNormalMapTexture", "MDLTexture", P_MDLNormalMapTexture, M_MDLNormalMapTexture, 0},
    {&MDLObjectContainer_c, &MDLObjectContainer_m, "MDLObjectContainer", "NSObject", P_MDLObjectContainer, M_MDLObjectContainer, 0},
    {&MDLPackedJointAnimation_c, &MDLPackedJointAnimation_m, "MDLPackedJointAnimation", "MDLObject", P_MDLPackedJointAnimation, M_MDLPackedJointAnimation, 0},
    {&MDLPathAssetResolver_c, &MDLPathAssetResolver_m, "MDLPathAssetResolver", "NSObject", P_MDLPathAssetResolver, M_MDLPathAssetResolver, 0},
    {&MDLPhotometricLight_c, &MDLPhotometricLight_m, "MDLPhotometricLight", "MDLPhysicallyPlausibleLight", P_MDLPhotometricLight, M_MDLPhotometricLight, 0},
    {&MDLScatteringFunction_c, &MDLScatteringFunction_m, "MDLScatteringFunction", "NSObject", P_MDLScatteringFunction, M_MDLScatteringFunction, 0},
    {&MDLPhysicallyPlausibleScatteringFunction_c, &MDLPhysicallyPlausibleScatteringFunction_m, "MDLPhysicallyPlausibleScatteringFunction", "MDLScatteringFunction", P_MDLPhysicallyPlausibleScatteringFunction, M_MDLPhysicallyPlausibleScatteringFunction, 0},
    {&MDLRelativeAssetResolver_c, &MDLRelativeAssetResolver_m, "MDLRelativeAssetResolver", "NSObject", P_MDLRelativeAssetResolver, M_MDLRelativeAssetResolver, 0},
    {&MDLSkeleton_c, &MDLSkeleton_m, "MDLSkeleton", "MDLObject", P_MDLSkeleton, M_MDLSkeleton, 0},
    {&MDLSkyCubeTexture_c, &MDLSkyCubeTexture_m, "MDLSkyCubeTexture", "MDLTexture", P_MDLSkyCubeTexture, M_MDLSkyCubeTexture, 0},
    {&MDLStereoscopicCamera_c, &MDLStereoscopicCamera_m, "MDLStereoscopicCamera", "MDLCamera", P_MDLStereoscopicCamera, M_MDLStereoscopicCamera, 0},
    {&MDLSubmesh_c, &MDLSubmesh_m, "MDLSubmesh", "NSObject", P_MDLSubmesh, M_MDLSubmesh, 0},
    {&MDLSubmeshTopology_c, &MDLSubmeshTopology_m, "MDLSubmeshTopology", "NSObject", P_MDLSubmeshTopology, M_MDLSubmeshTopology, 0},
    {&MDLTextureFilter_c, &MDLTextureFilter_m, "MDLTextureFilter", "NSObject", P_MDLTextureFilter, M_MDLTextureFilter, 0},
    {&MDLTextureSampler_c, &MDLTextureSampler_m, "MDLTextureSampler", "NSObject", P_MDLTextureSampler, M_MDLTextureSampler, 0},
    {&MDLTransform_c, &MDLTransform_m, "MDLTransform", "NSObject", P_MDLTransform, M_MDLTransform, 0},
    {&MDLTransformMatrixOp_c, &MDLTransformMatrixOp_m, "MDLTransformMatrixOp", "NSObject", P_MDLTransformMatrixOp, M_MDLTransformMatrixOp, 0},
    {&MDLTransformOrientOp_c, &MDLTransformOrientOp_m, "MDLTransformOrientOp", "NSObject", P_MDLTransformOrientOp, M_MDLTransformOrientOp, 0},
    {&MDLTransformRotateOp_c, &MDLTransformRotateOp_m, "MDLTransformRotateOp", "NSObject", P_MDLTransformRotateOp, M_MDLTransformRotateOp, 0},
    {&MDLTransformRotateXOp_c, &MDLTransformRotateXOp_m, "MDLTransformRotateXOp", "NSObject", P_MDLTransformRotateXOp, M_MDLTransformRotateXOp, 0},
    {&MDLTransformRotateYOp_c, &MDLTransformRotateYOp_m, "MDLTransformRotateYOp", "NSObject", P_MDLTransformRotateYOp, M_MDLTransformRotateYOp, 0},
    {&MDLTransformRotateZOp_c, &MDLTransformRotateZOp_m, "MDLTransformRotateZOp", "NSObject", P_MDLTransformRotateZOp, M_MDLTransformRotateZOp, 0},
    {&MDLTransformScaleOp_c, &MDLTransformScaleOp_m, "MDLTransformScaleOp", "NSObject", P_MDLTransformScaleOp, M_MDLTransformScaleOp, 0},
    {&MDLTransformStack_c, &MDLTransformStack_m, "MDLTransformStack", "NSObject", P_MDLTransformStack, M_MDLTransformStack, 0},
    {&MDLTransformTranslateOp_c, &MDLTransformTranslateOp_m, "MDLTransformTranslateOp", "NSObject", P_MDLTransformTranslateOp, M_MDLTransformTranslateOp, 0},
    {&MDLURLTexture_c, &MDLURLTexture_m, "MDLURLTexture", "MDLTexture", P_MDLURLTexture, M_MDLURLTexture, 0},
    {&MDLUtility_c, &MDLUtility_m, "MDLUtility", "NSObject", P_MDLUtility, M_MDLUtility, 0},
    {&MDLVertexAttribute_c, &MDLVertexAttribute_m, "MDLVertexAttribute", "NSObject", P_MDLVertexAttribute, M_MDLVertexAttribute, 0},
    {&MDLVertexAttributeData_c, &MDLVertexAttributeData_m, "MDLVertexAttributeData", "NSObject", P_MDLVertexAttributeData, M_MDLVertexAttributeData, 0},
    {&MDLVertexBufferLayout_c, &MDLVertexBufferLayout_m, "MDLVertexBufferLayout", "NSObject", P_MDLVertexBufferLayout, M_MDLVertexBufferLayout, 0},
    {&MDLVertexDescriptor_c, &MDLVertexDescriptor_m, "MDLVertexDescriptor", "NSObject", P_MDLVertexDescriptor, M_MDLVertexDescriptor, 0},
    {&MDLVoxelArray_c, &MDLVoxelArray_m, "MDLVoxelArray", "MDLObject", P_MDLVoxelArray, M_MDLVoxelArray, 0},
    {&NLContextualEmbedding_c, &NLContextualEmbedding_m, "NLContextualEmbedding", "NSObject", P_NLContextualEmbedding, M_NLContextualEmbedding, 0},
    {&NLContextualEmbeddingResult_c, &NLContextualEmbeddingResult_m, "NLContextualEmbeddingResult", "NSObject", P_NLContextualEmbeddingResult, M_NLContextualEmbeddingResult, 0},
    {&NLGazetteer_c, &NLGazetteer_m, "NLGazetteer", "NSObject", P_NLGazetteer, M_NLGazetteer, 0},
    {&NLModel_c, &NLModel_m, "NLModel", "NSObject", P_NLModel, M_NLModel, 0},
    {&NLModelConfiguration_c, &NLModelConfiguration_m, "NLModelConfiguration", "NSObject", P_NLModelConfiguration, M_NLModelConfiguration, 0},
    {&NIAlgorithmConvergence_c, &NIAlgorithmConvergence_m, "NIAlgorithmConvergence", "NSObject", P_NIAlgorithmConvergence, M_NIAlgorithmConvergence, 0},
    {&NIConfiguration_c, &NIConfiguration_m, "NIConfiguration", "NSObject", P_NIConfiguration, M_NIConfiguration, 0},
    {&NIDLTDOAConfiguration_c, &NIDLTDOAConfiguration_m, "NIDLTDOAConfiguration", "NIConfiguration", P_NIDLTDOAConfiguration, M_NIDLTDOAConfiguration, 0},
    {&NIDLTDOAMeasurement_c, &NIDLTDOAMeasurement_m, "NIDLTDOAMeasurement", "NSObject", P_NIDLTDOAMeasurement, M_NIDLTDOAMeasurement, 0},
    {&NIDLTDOAMeasurementFloorElevation_c, &NIDLTDOAMeasurementFloorElevation_m, "NIDLTDOAMeasurementFloorElevation", "NSObject", P_NIDLTDOAMeasurementFloorElevation, M_NIDLTDOAMeasurementFloorElevation, 0},
    {&NIDiscoveryToken_c, &NIDiscoveryToken_m, "NIDiscoveryToken", "NSObject", P_NIDiscoveryToken, M_NIDiscoveryToken, 0},
    {&NINearbyAccessoryConfiguration_c, &NINearbyAccessoryConfiguration_m, "NINearbyAccessoryConfiguration", "NIConfiguration", P_NINearbyAccessoryConfiguration, M_NINearbyAccessoryConfiguration, 0},
    {&NINearbyObject_c, &NINearbyObject_m, "NINearbyObject", "NSObject", P_NINearbyObject, M_NINearbyObject, 0},
    {&NINearbyPeerConfiguration_c, &NINearbyPeerConfiguration_m, "NINearbyPeerConfiguration", "NIConfiguration", P_NINearbyPeerConfiguration, M_NINearbyPeerConfiguration, 0},
    {&NISession_c, &NISession_m, "NISession", "NSObject", P_NISession, M_NISession, 0},
    {&OSLogEntryActivity_c, &OSLogEntryActivity_m, "OSLogEntryActivity", "OSLogEntry", P_OSLogEntryActivity, M_OSLogEntryActivity, 0},
    {&OSLogEntryBoundary_c, &OSLogEntryBoundary_m, "OSLogEntryBoundary", "OSLogEntry", P_OSLogEntryBoundary, M_OSLogEntryBoundary, 0},
    {&OSLogEntrySignpost_c, &OSLogEntrySignpost_m, "OSLogEntrySignpost", "OSLogEntry", P_OSLogEntrySignpost, M_OSLogEntrySignpost, 0},
    {&OSLogEnumerator_c, &OSLogEnumerator_m, "OSLogEnumerator", "NSEnumerator", P_OSLogEnumerator, M_OSLogEnumerator, 0},
    {&OSLogMessageComponent_c, &OSLogMessageComponent_m, "OSLogMessageComponent", "NSObject", P_OSLogMessageComponent, M_OSLogMessageComponent, 0},
    {&OSLogPosition_c, &OSLogPosition_m, "OSLogPosition", "NSObject", P_OSLogPosition, M_OSLogPosition, 0},
    {&PKConvertedBezierPoint_c, &PKConvertedBezierPoint_m, "PKConvertedBezierPoint", "NSObject", P_PKConvertedBezierPoint, M_PKConvertedBezierPoint, 0},
    {&PKDrawing_c, &PKDrawing_m, "PKDrawing", "NSObject", P_PKDrawing, M_PKDrawing, 0},
    {&PKTool_c, &PKTool_m, "PKTool", "NSObject", P_PKTool, M_PKTool, 0},
    {&PKEraserTool_c, &PKEraserTool_m, "PKEraserTool", "PKTool", P_PKEraserTool, M_PKEraserTool, 0},
    {&PKFloatRange_c, &PKFloatRange_m, "PKFloatRange", "NSObject", P_PKFloatRange, M_PKFloatRange, 0},
    {&PKInk_c, &PKInk_m, "PKInk", "NSObject", P_PKInk, M_PKInk, 0},
    {&PKInkingTool_c, &PKInkingTool_m, "PKInkingTool", "PKTool", P_PKInkingTool, M_PKInkingTool, 0},
    {&PKLassoTool_c, &PKLassoTool_m, "PKLassoTool", "PKTool", P_PKLassoTool, M_PKLassoTool, 0},
    {&PKStroke_c, &PKStroke_m, "PKStroke", "NSObject", P_PKStroke, M_PKStroke, 0},
    {&PKStrokePath_c, &PKStrokePath_m, "PKStrokePath", "NSObject", P_PKStrokePath, M_PKStrokePath, 0},
    {&PKStrokePoint_c, &PKStrokePoint_m, "PKStrokePoint", "NSObject", P_PKStrokePoint, M_PKStrokePoint, 0},
    {&PKStrokeRenderState_c, &PKStrokeRenderState_m, "PKStrokeRenderState", "NSObject", P_PKStrokeRenderState, M_PKStrokeRenderState, 0},
    {&PKToolPickerItem_c, &PKToolPickerItem_m, "PKToolPickerItem", "NSObject", P_PKToolPickerItem, M_PKToolPickerItem, 0},
    {&PKToolPickerEraserItem_c, &PKToolPickerEraserItem_m, "PKToolPickerEraserItem", "PKToolPickerItem", P_PKToolPickerEraserItem, M_PKToolPickerEraserItem, 0},
    {&PKToolPickerInkingItem_c, &PKToolPickerInkingItem_m, "PKToolPickerInkingItem", "PKToolPickerItem", P_PKToolPickerInkingItem, M_PKToolPickerInkingItem, 0},
    {&PHAssetExtendedMetadata_c, &PHAssetExtendedMetadata_m, "PHAssetExtendedMetadata", "NSObject", P_PHAssetExtendedMetadata, M_PHAssetExtendedMetadata, 0},
    {&PHObject_c, &PHObject_m, "PHObject", "NSObject", P_PHObject, M_PHObject, 0},
    {&PHAssetResourceUploadJob_c, &PHAssetResourceUploadJob_m, "PHAssetResourceUploadJob", "PHObject", P_PHAssetResourceUploadJob, M_PHAssetResourceUploadJob, 0},
    {&PHChangeRequest_c, &PHChangeRequest_m, "PHChangeRequest", "NSObject", P_PHChangeRequest, M_PHChangeRequest, 0},
    {&PHAssetResourceUploadJobChangeRequest_c, &PHAssetResourceUploadJobChangeRequest_m, "PHAssetResourceUploadJobChangeRequest", "PHChangeRequest", P_PHAssetResourceUploadJobChangeRequest, M_PHAssetResourceUploadJobChangeRequest, 0},
    {&PHAssetResourceUploadJobOptions_c, &PHAssetResourceUploadJobOptions_m, "PHAssetResourceUploadJobOptions", "NSObject", P_PHAssetResourceUploadJobOptions, M_PHAssetResourceUploadJobOptions, 0},
    {&PHCloudIdentifier_c, &PHCloudIdentifier_m, "PHCloudIdentifier", "NSObject", P_PHCloudIdentifier, M_PHCloudIdentifier, 1},
    {&PHCloudIdentifierMapping_c, &PHCloudIdentifierMapping_m, "PHCloudIdentifierMapping", "NSObject", P_PHCloudIdentifierMapping, M_PHCloudIdentifierMapping, 0},
    {&PHCollection_c, &PHCollection_m, "PHCollection", "PHObject", P_PHCollection, M_PHCollection, 0},
    {&PHCollectionListChangeRequest_c, &PHCollectionListChangeRequest_m, "PHCollectionListChangeRequest", "PHChangeRequest", P_PHCollectionListChangeRequest, M_PHCollectionListChangeRequest, 0},
    {&PHContentEditingInput_c, &PHContentEditingInput_m, "PHContentEditingInput", "NSObject", P_PHContentEditingInput, M_PHContentEditingInput, 0},
    {&PHLivePhotoEditingContext_c, &PHLivePhotoEditingContext_m, "PHLivePhotoEditingContext", "NSObject", P_PHLivePhotoEditingContext, M_PHLivePhotoEditingContext, 0},
    {&PHLocalIdentifierMapping_c, &PHLocalIdentifierMapping_m, "PHLocalIdentifierMapping", "NSObject", P_PHLocalIdentifierMapping, M_PHLocalIdentifierMapping, 0},
    {&PHPersistentChange_c, &PHPersistentChange_m, "PHPersistentChange", "NSObject", P_PHPersistentChange, M_PHPersistentChange, 0},
    {&PHPersistentChangeFetchResult_c, &PHPersistentChangeFetchResult_m, "PHPersistentChangeFetchResult", "NSObject", P_PHPersistentChangeFetchResult, M_PHPersistentChangeFetchResult, 0},
    {&PHPersistentChangeToken_c, &PHPersistentChangeToken_m, "PHPersistentChangeToken", "NSObject", P_PHPersistentChangeToken, M_PHPersistentChangeToken, 0},
    {&PHPersistentObjectChangeDetails_c, &PHPersistentObjectChangeDetails_m, "PHPersistentObjectChangeDetails", "NSObject", P_PHPersistentObjectChangeDetails, M_PHPersistentObjectChangeDetails, 0},
    {&PHProject_c, &PHProject_m, "PHProject", "PHAssetCollection", P_PHProject, M_PHProject, 0},
    {&PHProjectChangeRequest_c, &PHProjectChangeRequest_m, "PHProjectChangeRequest", "PHChangeRequest", P_PHProjectChangeRequest, M_PHProjectChangeRequest, 0},
    {&NSPreferencePane_c, &NSPreferencePane_m, "NSPreferencePane", "NSObject", P_NSPreferencePane, M_NSPreferencePane, 0},
    {&PKPushCredentials_c, &PKPushCredentials_m, "PKPushCredentials", "NSObject", P_PKPushCredentials, M_PKPushCredentials, 0},
    {&PKPushPayload_c, &PKPushPayload_m, "PKPushPayload", "NSObject", P_PKPushPayload, M_PKPushPayload, 0},
    {&PKVoIPPushMetadata_c, &PKVoIPPushMetadata_m, "PKVoIPPushMetadata", "NSObject", P_PKVoIPPushMetadata, M_PKVoIPPushMetadata, 0},
    {&QuartzFilter_c, &QuartzFilter_m, "QuartzFilter", "NSObject", P_QuartzFilter, M_QuartzFilter, 0},
    {&QuartzFilterManager_c, &QuartzFilterManager_m, "QuartzFilterManager", "NSObject", P_QuartzFilterManager, M_QuartzFilterManager, 0},
    {&QuartzFilterView_c, &QuartzFilterView_m, "QuartzFilterView", "NSView", P_QuartzFilterView, M_QuartzFilterView, 0},
    {&SCNConstraint_c, &SCNConstraint_m, "SCNConstraint", "NSObject", P_SCNConstraint, M_SCNConstraint, 0},
    {&SCNAccelerationConstraint_c, &SCNAccelerationConstraint_m, "SCNAccelerationConstraint", "SCNConstraint", P_SCNAccelerationConstraint, M_SCNAccelerationConstraint, 0},
    {&SCNAnimation_c, &SCNAnimation_m, "SCNAnimation", "NSObject", P_SCNAnimation, M_SCNAnimation, 0},
    {&SCNAnimationEvent_c, &SCNAnimationEvent_m, "SCNAnimationEvent", "NSObject", P_SCNAnimationEvent, M_SCNAnimationEvent, 0},
    {&SCNAnimationPlayer_c, &SCNAnimationPlayer_m, "SCNAnimationPlayer", "NSObject", P_SCNAnimationPlayer, M_SCNAnimationPlayer, 0},
    {&SCNAudioPlayer_c, &SCNAudioPlayer_m, "SCNAudioPlayer", "NSObject", P_SCNAudioPlayer, M_SCNAudioPlayer, 0},
    {&SCNAudioSource_c, &SCNAudioSource_m, "SCNAudioSource", "NSObject", P_SCNAudioSource, M_SCNAudioSource, 0},
    {&SCNAvoidOccluderConstraint_c, &SCNAvoidOccluderConstraint_m, "SCNAvoidOccluderConstraint", "SCNConstraint", P_SCNAvoidOccluderConstraint, M_SCNAvoidOccluderConstraint, 0},
    {&SCNBillboardConstraint_c, &SCNBillboardConstraint_m, "SCNBillboardConstraint", "SCNConstraint", P_SCNBillboardConstraint, M_SCNBillboardConstraint, 0},
    {&SCNBox_c, &SCNBox_m, "SCNBox", "SCNGeometry", P_SCNBox, M_SCNBox, 0},
    {&SCNCameraController_c, &SCNCameraController_m, "SCNCameraController", "NSObject", P_SCNCameraController, M_SCNCameraController, 0},
    {&SCNCapsule_c, &SCNCapsule_m, "SCNCapsule", "SCNGeometry", P_SCNCapsule, M_SCNCapsule, 0},
    {&SCNCone_c, &SCNCone_m, "SCNCone", "SCNGeometry", P_SCNCone, M_SCNCone, 0},
    {&SCNCylinder_c, &SCNCylinder_m, "SCNCylinder", "SCNGeometry", P_SCNCylinder, M_SCNCylinder, 0},
    {&SCNDistanceConstraint_c, &SCNDistanceConstraint_m, "SCNDistanceConstraint", "SCNConstraint", P_SCNDistanceConstraint, M_SCNDistanceConstraint, 0},
    {&SCNGeometryElement_c, &SCNGeometryElement_m, "SCNGeometryElement", "NSObject", P_SCNGeometryElement, M_SCNGeometryElement, 0},
    {&SCNGeometrySource_c, &SCNGeometrySource_m, "SCNGeometrySource", "NSObject", P_SCNGeometrySource, M_SCNGeometrySource, 0},
    {&SCNGeometryTessellator_c, &SCNGeometryTessellator_m, "SCNGeometryTessellator", "NSObject", P_SCNGeometryTessellator, M_SCNGeometryTessellator, 0},
    {&SCNHitTestResult_c, &SCNHitTestResult_m, "SCNHitTestResult", "NSObject", P_SCNHitTestResult, M_SCNHitTestResult, 0},
    {&SCNIKConstraint_c, &SCNIKConstraint_m, "SCNIKConstraint", "SCNConstraint", P_SCNIKConstraint, M_SCNIKConstraint, 0},
    {&SCNLayer_c, &SCNLayer_m, "SCNLayer", "CAOpenGLLayer", P_SCNLayer, M_SCNLayer, 0},
    {&SCNLevelOfDetail_c, &SCNLevelOfDetail_m, "SCNLevelOfDetail", "NSObject", P_SCNLevelOfDetail, M_SCNLevelOfDetail, 0},
    {&SCNLookAtConstraint_c, &SCNLookAtConstraint_m, "SCNLookAtConstraint", "SCNConstraint", P_SCNLookAtConstraint, M_SCNLookAtConstraint, 0},
    {&SCNMaterialProperty_c, &SCNMaterialProperty_m, "SCNMaterialProperty", "NSObject", P_SCNMaterialProperty, M_SCNMaterialProperty, 0},
    {&SCNMorpher_c, &SCNMorpher_m, "SCNMorpher", "NSObject", P_SCNMorpher, M_SCNMorpher, 0},
    {&SCNPhysicsBehavior_c, &SCNPhysicsBehavior_m, "SCNPhysicsBehavior", "NSObject", P_SCNPhysicsBehavior, M_SCNPhysicsBehavior, 0},
    {&SCNPhysicsBallSocketJoint_c, &SCNPhysicsBallSocketJoint_m, "SCNPhysicsBallSocketJoint", "SCNPhysicsBehavior", P_SCNPhysicsBallSocketJoint, M_SCNPhysicsBallSocketJoint, 0},
    {&SCNPhysicsBody_c, &SCNPhysicsBody_m, "SCNPhysicsBody", "NSObject", P_SCNPhysicsBody, M_SCNPhysicsBody, 0},
    {&SCNPhysicsConeTwistJoint_c, &SCNPhysicsConeTwistJoint_m, "SCNPhysicsConeTwistJoint", "SCNPhysicsBehavior", P_SCNPhysicsConeTwistJoint, M_SCNPhysicsConeTwistJoint, 0},
    {&SCNPhysicsContact_c, &SCNPhysicsContact_m, "SCNPhysicsContact", "NSObject", P_SCNPhysicsContact, M_SCNPhysicsContact, 0},
    {&SCNPhysicsField_c, &SCNPhysicsField_m, "SCNPhysicsField", "NSObject", P_SCNPhysicsField, M_SCNPhysicsField, 0},
    {&SCNPhysicsHingeJoint_c, &SCNPhysicsHingeJoint_m, "SCNPhysicsHingeJoint", "SCNPhysicsBehavior", P_SCNPhysicsHingeJoint, M_SCNPhysicsHingeJoint, 0},
    {&SCNPhysicsShape_c, &SCNPhysicsShape_m, "SCNPhysicsShape", "NSObject", P_SCNPhysicsShape, M_SCNPhysicsShape, 0},
    {&SCNPhysicsSliderJoint_c, &SCNPhysicsSliderJoint_m, "SCNPhysicsSliderJoint", "SCNPhysicsBehavior", P_SCNPhysicsSliderJoint, M_SCNPhysicsSliderJoint, 0},
    {&SCNPhysicsVehicle_c, &SCNPhysicsVehicle_m, "SCNPhysicsVehicle", "SCNPhysicsBehavior", P_SCNPhysicsVehicle, M_SCNPhysicsVehicle, 0},
    {&SCNPhysicsVehicleWheel_c, &SCNPhysicsVehicleWheel_m, "SCNPhysicsVehicleWheel", "NSObject", P_SCNPhysicsVehicleWheel, M_SCNPhysicsVehicleWheel, 0},
    {&SCNPhysicsWorld_c, &SCNPhysicsWorld_m, "SCNPhysicsWorld", "NSObject", P_SCNPhysicsWorld, M_SCNPhysicsWorld, 0},
    {&SCNProgram_c, &SCNProgram_m, "SCNProgram", "NSObject", P_SCNProgram, M_SCNProgram, 0},
    {&SCNPyramid_c, &SCNPyramid_m, "SCNPyramid", "SCNGeometry", P_SCNPyramid, M_SCNPyramid, 0},
    {&SCNReferenceNode_c, &SCNReferenceNode_m, "SCNReferenceNode", "SCNNode", P_SCNReferenceNode, M_SCNReferenceNode, 0},
    {&SCNRenderer_c, &SCNRenderer_m, "SCNRenderer", "NSObject", P_SCNRenderer, M_SCNRenderer, 0},
    {&SCNReplicatorConstraint_c, &SCNReplicatorConstraint_m, "SCNReplicatorConstraint", "SCNConstraint", P_SCNReplicatorConstraint, M_SCNReplicatorConstraint, 0},
    {&SCNSceneSource_c, &SCNSceneSource_m, "SCNSceneSource", "NSObject", P_SCNSceneSource, M_SCNSceneSource, 0},
    {&SCNShape_c, &SCNShape_m, "SCNShape", "SCNGeometry", P_SCNShape, M_SCNShape, 0},
    {&SCNSkinner_c, &SCNSkinner_m, "SCNSkinner", "NSObject", P_SCNSkinner, M_SCNSkinner, 0},
    {&SCNSliderConstraint_c, &SCNSliderConstraint_m, "SCNSliderConstraint", "SCNConstraint", P_SCNSliderConstraint, M_SCNSliderConstraint, 0},
    {&SCNSphere_c, &SCNSphere_m, "SCNSphere", "SCNGeometry", P_SCNSphere, M_SCNSphere, 0},
    {&SCNTechnique_c, &SCNTechnique_m, "SCNTechnique", "NSObject", P_SCNTechnique, M_SCNTechnique, 0},
    {&SCNText_c, &SCNText_m, "SCNText", "SCNGeometry", P_SCNText, M_SCNText, 0},
    {&SCNTimingFunction_c, &SCNTimingFunction_m, "SCNTimingFunction", "NSObject", P_SCNTimingFunction, M_SCNTimingFunction, 0},
    {&SCNTorus_c, &SCNTorus_m, "SCNTorus", "SCNGeometry", P_SCNTorus, M_SCNTorus, 0},
    {&SCNTransformConstraint_c, &SCNTransformConstraint_m, "SCNTransformConstraint", "SCNConstraint", P_SCNTransformConstraint, M_SCNTransformConstraint, 0},
    {&SCNTube_c, &SCNTube_m, "SCNTube", "SCNGeometry", P_SCNTube, M_SCNTube, 0},
    {&SCClipBufferingOutput_c, &SCClipBufferingOutput_m, "SCClipBufferingOutput", "NSObject", P_SCClipBufferingOutput, M_SCClipBufferingOutput, 0},
    {&SCRecordingEditor_c, &SCRecordingEditor_m, "SCRecordingEditor", "NSObject", P_SCRecordingEditor, M_SCRecordingEditor, 0},
    {&SCScreenshotConfiguration_c, &SCScreenshotConfiguration_m, "SCScreenshotConfiguration", "NSObject", P_SCScreenshotConfiguration, M_SCScreenshotConfiguration, 0},
    {&SCScreenshotOutput_c, &SCScreenshotOutput_m, "SCScreenshotOutput", "NSObject", P_SCScreenshotOutput, M_SCScreenshotOutput, 0},
    {&SCVideoEffectOutput_c, &SCVideoEffectOutput_m, "SCVideoEffectOutput", "NSObject", P_SCVideoEffectOutput, M_SCVideoEffectOutput, 0},
    {&ScreenSaverDefaults_c, &ScreenSaverDefaults_m, "ScreenSaverDefaults", "NSUserDefaults", P_ScreenSaverDefaults, M_ScreenSaverDefaults, 0},
    {&ScreenSaverView_c, &ScreenSaverView_m, "ScreenSaverView", "NSView", P_ScreenSaverView, M_ScreenSaverView, 0},
    {&SFAuthorizationPluginView_c, &SFAuthorizationPluginView_m, "SFAuthorizationPluginView", "NSObject", P_SFAuthorizationPluginView, M_SFAuthorizationPluginView, 0},
    {&SFAuthorizationView_c, &SFAuthorizationView_m, "SFAuthorizationView", "NSView", P_SFAuthorizationView, M_SFAuthorizationView, 0},
    {&SFCertificateView_c, &SFCertificateView_m, "SFCertificateView", "NSVisualEffectView", P_SFCertificateView, M_SFCertificateView, 0},
    {&SFKeychainSavePanel_c, &SFKeychainSavePanel_m, "SFKeychainSavePanel", "NSSavePanel", P_SFKeychainSavePanel, M_SFKeychainSavePanel, 0},
    {&SFKeychainSettingsPanel_c, &SFKeychainSettingsPanel_m, "SFKeychainSettingsPanel", "NSPanel", P_SFKeychainSettingsPanel, M_SFKeychainSettingsPanel, 0},
    {&SFCertificatePresentation_c, &SFCertificatePresentation_m, "SFCertificatePresentation", "NSObject", P_SFCertificatePresentation, M_SFCertificatePresentation, 0},
    {&SRDevice_c, &SRDevice_m, "SRDevice", "NSObject", P_SRDevice, M_SRDevice, 0},
    {&SRFetchRequest_c, &SRFetchRequest_m, "SRFetchRequest", "NSObject", P_SRFetchRequest, M_SRFetchRequest, 0},
    {&SRFetchResult_c, &SRFetchResult_m, "SRFetchResult", "NSObject", P_SRFetchResult, M_SRFetchResult, 0},
    {&SRSensorReader_c, &SRSensorReader_m, "SRSensorReader", "NSObject", P_SRSensorReader, M_SRSensorReader, 0},
    {&SRSourceDevice_c, &SRSourceDevice_m, "SRSourceDevice", "NSObject", P_SRSourceDevice, M_SRSourceDevice, 0},
    {&SWAttributionView_c, &SWAttributionView_m, "SWAttributionView", "NSView", P_SWAttributionView, M_SWAttributionView, 0},
    {&SWHighlight_c, &SWHighlight_m, "SWHighlight", "NSObject", P_SWHighlight, M_SWHighlight, 0},
    {&SWCollaborationHighlight_c, &SWCollaborationHighlight_m, "SWCollaborationHighlight", "SWHighlight", P_SWCollaborationHighlight, M_SWCollaborationHighlight, 0},
    {&SWCollaborationView_c, &SWCollaborationView_m, "SWCollaborationView", "NSView", P_SWCollaborationView, M_SWCollaborationView, 0},
    {&SWHighlightCenter_c, &SWHighlightCenter_m, "SWHighlightCenter", "NSObject", P_SWHighlightCenter, M_SWHighlightCenter, 0},
    {&SWHighlightChangeEvent_c, &SWHighlightChangeEvent_m, "SWHighlightChangeEvent", "NSObject", P_SWHighlightChangeEvent, M_SWHighlightChangeEvent, 0},
    {&SWHighlightMembershipEvent_c, &SWHighlightMembershipEvent_m, "SWHighlightMembershipEvent", "NSObject", P_SWHighlightMembershipEvent, M_SWHighlightMembershipEvent, 0},
    {&SWHighlightMentionEvent_c, &SWHighlightMentionEvent_m, "SWHighlightMentionEvent", "NSObject", P_SWHighlightMentionEvent, M_SWHighlightMentionEvent, 0},
    {&SWHighlightPersistenceEvent_c, &SWHighlightPersistenceEvent_m, "SWHighlightPersistenceEvent", "NSObject", P_SWHighlightPersistenceEvent, M_SWHighlightPersistenceEvent, 0},
    {&SWRemoveParticipantAlert_c, &SWRemoveParticipantAlert_m, "SWRemoveParticipantAlert", "NSObject", P_SWRemoveParticipantAlert, M_SWRemoveParticipantAlert, 0},
    {&SLComposeServiceViewController_c, &SLComposeServiceViewController_m, "SLComposeServiceViewController", "NSViewController", P_SLComposeServiceViewController, M_SLComposeServiceViewController, 0},
    {&SLRequest_c, &SLRequest_m, "SLRequest", "NSObject", P_SLRequest, M_SLRequest, 0},
    {&SK3DNode_c, &SK3DNode_m, "SK3DNode", "SKNode", P_SK3DNode, M_SK3DNode, 0},
    {&SKAttribute_c, &SKAttribute_m, "SKAttribute", "NSObject", P_SKAttribute, M_SKAttribute, 0},
    {&SKAttributeValue_c, &SKAttributeValue_m, "SKAttributeValue", "NSObject", P_SKAttributeValue, M_SKAttributeValue, 0},
    {&SKAudioNode_c, &SKAudioNode_m, "SKAudioNode", "SKNode", P_SKAudioNode, M_SKAudioNode, 0},
    {&SKCameraNode_c, &SKCameraNode_m, "SKCameraNode", "SKNode", P_SKCameraNode, M_SKCameraNode, 0},
    {&SKConstraint_c, &SKConstraint_m, "SKConstraint", "NSObject", P_SKConstraint, M_SKConstraint, 0},
    {&SKCropNode_c, &SKCropNode_m, "SKCropNode", "SKNode", P_SKCropNode, M_SKCropNode, 0},
    {&SKFieldNode_c, &SKFieldNode_m, "SKFieldNode", "SKNode", P_SKFieldNode, M_SKFieldNode, 0},
    {&SKLightNode_c, &SKLightNode_m, "SKLightNode", "SKNode", P_SKLightNode, M_SKLightNode, 0},
    {&SKMutableTexture_c, &SKMutableTexture_m, "SKMutableTexture", "SKTexture", P_SKMutableTexture, M_SKMutableTexture, 0},
    {&SKPhysicsContact_c, &SKPhysicsContact_m, "SKPhysicsContact", "NSObject", P_SKPhysicsContact, M_SKPhysicsContact, 0},
    {&SKPhysicsJoint_c, &SKPhysicsJoint_m, "SKPhysicsJoint", "NSObject", P_SKPhysicsJoint, M_SKPhysicsJoint, 0},
    {&SKPhysicsJointFixed_c, &SKPhysicsJointFixed_m, "SKPhysicsJointFixed", "SKPhysicsJoint", P_SKPhysicsJointFixed, M_SKPhysicsJointFixed, 0},
    {&SKPhysicsJointLimit_c, &SKPhysicsJointLimit_m, "SKPhysicsJointLimit", "SKPhysicsJoint", P_SKPhysicsJointLimit, M_SKPhysicsJointLimit, 0},
    {&SKPhysicsJointPin_c, &SKPhysicsJointPin_m, "SKPhysicsJointPin", "SKPhysicsJoint", P_SKPhysicsJointPin, M_SKPhysicsJointPin, 0},
    {&SKPhysicsJointSliding_c, &SKPhysicsJointSliding_m, "SKPhysicsJointSliding", "SKPhysicsJoint", P_SKPhysicsJointSliding, M_SKPhysicsJointSliding, 0},
    {&SKPhysicsJointSpring_c, &SKPhysicsJointSpring_m, "SKPhysicsJointSpring", "SKPhysicsJoint", P_SKPhysicsJointSpring, M_SKPhysicsJointSpring, 0},
    {&SKPhysicsWorld_c, &SKPhysicsWorld_m, "SKPhysicsWorld", "NSObject", P_SKPhysicsWorld, M_SKPhysicsWorld, 0},
    {&SKRange_c, &SKRange_m, "SKRange", "NSObject", P_SKRange, M_SKRange, 0},
    {&SKReachConstraints_c, &SKReachConstraints_m, "SKReachConstraints", "NSObject", P_SKReachConstraints, M_SKReachConstraints, 0},
    {&SKReferenceNode_c, &SKReferenceNode_m, "SKReferenceNode", "SKNode", P_SKReferenceNode, M_SKReferenceNode, 0},
    {&SKRegion_c, &SKRegion_m, "SKRegion", "NSObject", P_SKRegion, M_SKRegion, 0},
    {&SKRenderer_c, &SKRenderer_m, "SKRenderer", "NSObject", P_SKRenderer, M_SKRenderer, 0},
    {&SKShader_c, &SKShader_m, "SKShader", "NSObject", P_SKShader, M_SKShader, 0},
    {&SKTextureAtlas_c, &SKTextureAtlas_m, "SKTextureAtlas", "NSObject", P_SKTextureAtlas, M_SKTextureAtlas, 0},
    {&SKTileDefinition_c, &SKTileDefinition_m, "SKTileDefinition", "NSObject", P_SKTileDefinition, M_SKTileDefinition, 0},
    {&SKTileGroup_c, &SKTileGroup_m, "SKTileGroup", "NSObject", P_SKTileGroup, M_SKTileGroup, 0},
    {&SKTileGroupRule_c, &SKTileGroupRule_m, "SKTileGroupRule", "NSObject", P_SKTileGroupRule, M_SKTileGroupRule, 0},
    {&SKTileMapNode_c, &SKTileMapNode_m, "SKTileMapNode", "SKNode", P_SKTileMapNode, M_SKTileMapNode, 0},
    {&SKTileSet_c, &SKTileSet_m, "SKTileSet", "NSObject", P_SKTileSet, M_SKTileSet, 0},
    {&SKTransformNode_c, &SKTransformNode_m, "SKTransformNode", "SKNode", P_SKTransformNode, M_SKTransformNode, 0},
    {&SKTransition_c, &SKTransition_m, "SKTransition", "NSObject", P_SKTransition, M_SKTransition, 0},
    {&SKUniform_c, &SKUniform_m, "SKUniform", "NSObject", P_SKUniform, M_SKUniform, 0},
    {&SKVideoNode_c, &SKVideoNode_m, "SKVideoNode", "SKNode", P_SKVideoNode, M_SKVideoNode, 0},
    {&SKWarpGeometry_c, &SKWarpGeometry_m, "SKWarpGeometry", "NSObject", P_SKWarpGeometry, M_SKWarpGeometry, 0},
    {&SKWarpGeometryGrid_c, &SKWarpGeometryGrid_m, "SKWarpGeometryGrid", "SKWarpGeometry", P_SKWarpGeometryGrid, M_SKWarpGeometryGrid, 0},
    {&SKArcadeService_c, &SKArcadeService_m, "SKArcadeService", "NSObject", P_SKArcadeService, M_SKArcadeService, 0},
    {&SKCloudServiceController_c, &SKCloudServiceController_m, "SKCloudServiceController", "NSObject", P_SKCloudServiceController, M_SKCloudServiceController, 0},
    {&SKProductStorePromotionController_c, &SKProductStorePromotionController_m, "SKProductStorePromotionController", "NSObject", P_SKProductStorePromotionController, M_SKProductStorePromotionController, 0},
    {&SKProductSubscriptionPeriod_c, &SKProductSubscriptionPeriod_m, "SKProductSubscriptionPeriod", "NSObject", P_SKProductSubscriptionPeriod, M_SKProductSubscriptionPeriod, 0},
    {&SKStoreProductViewController_c, &SKStoreProductViewController_m, "SKStoreProductViewController", "NSViewController", P_SKStoreProductViewController, M_SKStoreProductViewController, 0},
    {&SKStorefront_c, &SKStorefront_m, "SKStorefront", "NSObject", P_SKStorefront, M_SKStorefront, 0},
    {&NSSymbolEffect_c, &NSSymbolEffect_m, "NSSymbolEffect", "NSObject", P_NSSymbolEffect, M_NSSymbolEffect, 0},
    {&NSSymbolAppearEffect_c, &NSSymbolAppearEffect_m, "NSSymbolAppearEffect", "NSSymbolEffect", P_NSSymbolAppearEffect, M_NSSymbolAppearEffect, 0},
    {&NSSymbolContentTransition_c, &NSSymbolContentTransition_m, "NSSymbolContentTransition", "NSObject", P_NSSymbolContentTransition, M_NSSymbolContentTransition, 0},
    {&NSSymbolAutomaticContentTransition_c, &NSSymbolAutomaticContentTransition_m, "NSSymbolAutomaticContentTransition", "NSSymbolContentTransition", P_NSSymbolAutomaticContentTransition, M_NSSymbolAutomaticContentTransition, 0},
    {&NSSymbolBounceEffect_c, &NSSymbolBounceEffect_m, "NSSymbolBounceEffect", "NSSymbolEffect", P_NSSymbolBounceEffect, M_NSSymbolBounceEffect, 0},
    {&NSSymbolBreatheEffect_c, &NSSymbolBreatheEffect_m, "NSSymbolBreatheEffect", "NSSymbolEffect", P_NSSymbolBreatheEffect, M_NSSymbolBreatheEffect, 0},
    {&NSSymbolDisappearEffect_c, &NSSymbolDisappearEffect_m, "NSSymbolDisappearEffect", "NSSymbolEffect", P_NSSymbolDisappearEffect, M_NSSymbolDisappearEffect, 0},
    {&NSSymbolDrawOffEffect_c, &NSSymbolDrawOffEffect_m, "NSSymbolDrawOffEffect", "NSSymbolEffect", P_NSSymbolDrawOffEffect, M_NSSymbolDrawOffEffect, 0},
    {&NSSymbolDrawOnEffect_c, &NSSymbolDrawOnEffect_m, "NSSymbolDrawOnEffect", "NSSymbolEffect", P_NSSymbolDrawOnEffect, M_NSSymbolDrawOnEffect, 0},
    {&NSSymbolEffectOptions_c, &NSSymbolEffectOptions_m, "NSSymbolEffectOptions", "NSObject", P_NSSymbolEffectOptions, M_NSSymbolEffectOptions, 0},
    {&NSSymbolEffectOptionsRepeatBehavior_c, &NSSymbolEffectOptionsRepeatBehavior_m, "NSSymbolEffectOptionsRepeatBehavior", "NSObject", P_NSSymbolEffectOptionsRepeatBehavior, M_NSSymbolEffectOptionsRepeatBehavior, 0},
    {&NSSymbolMagicReplaceContentTransition_c, &NSSymbolMagicReplaceContentTransition_m, "NSSymbolMagicReplaceContentTransition", "NSSymbolContentTransition", P_NSSymbolMagicReplaceContentTransition, M_NSSymbolMagicReplaceContentTransition, 0},
    {&NSSymbolPulseEffect_c, &NSSymbolPulseEffect_m, "NSSymbolPulseEffect", "NSSymbolEffect", P_NSSymbolPulseEffect, M_NSSymbolPulseEffect, 0},
    {&NSSymbolReplaceContentTransition_c, &NSSymbolReplaceContentTransition_m, "NSSymbolReplaceContentTransition", "NSSymbolContentTransition", P_NSSymbolReplaceContentTransition, M_NSSymbolReplaceContentTransition, 0},
    {&NSSymbolRotateEffect_c, &NSSymbolRotateEffect_m, "NSSymbolRotateEffect", "NSSymbolEffect", P_NSSymbolRotateEffect, M_NSSymbolRotateEffect, 0},
    {&NSSymbolScaleEffect_c, &NSSymbolScaleEffect_m, "NSSymbolScaleEffect", "NSSymbolEffect", P_NSSymbolScaleEffect, M_NSSymbolScaleEffect, 0},
    {&NSSymbolVariableColorEffect_c, &NSSymbolVariableColorEffect_m, "NSSymbolVariableColorEffect", "NSSymbolEffect", P_NSSymbolVariableColorEffect, M_NSSymbolVariableColorEffect, 0},
    {&NSSymbolWiggleEffect_c, &NSSymbolWiggleEffect_m, "NSSymbolWiggleEffect", "NSSymbolEffect", P_NSSymbolWiggleEffect, M_NSSymbolWiggleEffect, 0},
    {&OSSystemExtensionInfo_c, &OSSystemExtensionInfo_m, "OSSystemExtensionInfo", "NSObject", P_OSSystemExtensionInfo, M_OSSystemExtensionInfo, 0},
    {&OSSystemExtensionsWorkspace_c, &OSSystemExtensionsWorkspace_m, "OSSystemExtensionsWorkspace", "NSObject", P_OSSystemExtensionsWorkspace, M_OSSystemExtensionsWorkspace, 0},
    {&UNLocationNotificationTrigger_c, &UNLocationNotificationTrigger_m, "UNLocationNotificationTrigger", "UNNotificationTrigger", P_UNLocationNotificationTrigger, M_UNLocationNotificationTrigger, 0},
    {&UNNotificationAttributedMessageContext_c, &UNNotificationAttributedMessageContext_m, "UNNotificationAttributedMessageContext", "NSObject", P_UNNotificationAttributedMessageContext, M_UNNotificationAttributedMessageContext, 0},
    {&VSAccountApplicationProvider_c, &VSAccountApplicationProvider_m, "VSAccountApplicationProvider", "NSObject", P_VSAccountApplicationProvider, M_VSAccountApplicationProvider, 0},
    {&VSAccountManager_c, &VSAccountManager_m, "VSAccountManager", "NSObject", P_VSAccountManager, M_VSAccountManager, 0},
    {&VSAccountManagerResult_c, &VSAccountManagerResult_m, "VSAccountManagerResult", "NSObject", P_VSAccountManagerResult, M_VSAccountManagerResult, 0},
    {&VSAccountMetadata_c, &VSAccountMetadata_m, "VSAccountMetadata", "NSObject", P_VSAccountMetadata, M_VSAccountMetadata, 0},
    {&VSAccountMetadataRequest_c, &VSAccountMetadataRequest_m, "VSAccountMetadataRequest", "NSObject", P_VSAccountMetadataRequest, M_VSAccountMetadataRequest, 0},
    {&VSAccountProviderResponse_c, &VSAccountProviderResponse_m, "VSAccountProviderResponse", "NSObject", P_VSAccountProviderResponse, M_VSAccountProviderResponse, 0},
    {&VSAppleSubscription_c, &VSAppleSubscription_m, "VSAppleSubscription", "NSObject", P_VSAppleSubscription, M_VSAppleSubscription, 0},
    {&VSAutoSignInToken_c, &VSAutoSignInToken_m, "VSAutoSignInToken", "NSObject", P_VSAutoSignInToken, M_VSAutoSignInToken, 0},
    {&VSSubscription_c, &VSSubscription_m, "VSSubscription", "NSObject", P_VSSubscription, M_VSSubscription, 0},
    {&VSSubscriptionRegistrationCenter_c, &VSSubscriptionRegistrationCenter_m, "VSSubscriptionRegistrationCenter", "NSObject", P_VSSubscriptionRegistrationCenter, M_VSSubscriptionRegistrationCenter, 0},
    {&VSUserAccount_c, &VSUserAccount_m, "VSUserAccount", "NSObject", P_VSUserAccount, M_VSUserAccount, 0},
    {&VSUserAccountManager_c, &VSUserAccountManager_m, "VSUserAccountManager", "NSObject", P_VSUserAccountManager, M_VSUserAccountManager, 0},
};
