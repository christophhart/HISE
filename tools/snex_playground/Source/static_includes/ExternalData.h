#if SNEX_STATIC_CHECKS
// object definition: 

// assertions: 
static_assert(std::is_standard_layout<ExternalData>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(ExternalData) == 40, "SNEX ABI mismatch: ExternalData size");
static_assert(alignof(ExternalData) == 8, "SNEX ABI mismatch: ExternalData alignment");
static_assert(offsetof(ExternalData, dataType) == 0, "SNEX ABI mismatch: ExternalData::dataType offset");
static_assert(sizeof(decltype(ExternalData::dataType)) == 4, "SNEX ABI mismatch: ExternalData::dataType size");
static_assert(offsetof(ExternalData, numSamples) == 4, "SNEX ABI mismatch: ExternalData::numSamples offset");
static_assert(sizeof(decltype(ExternalData::numSamples)) == 4, "SNEX ABI mismatch: ExternalData::numSamples size");
static_assert(offsetof(ExternalData, numChannels) == 8, "SNEX ABI mismatch: ExternalData::numChannels offset");
static_assert(sizeof(decltype(ExternalData::numChannels)) == 4, "SNEX ABI mismatch: ExternalData::numChannels size");
static_assert(offsetof(ExternalData, isXYZAudioData) == 12, "SNEX ABI mismatch: ExternalData::isXYZAudioData offset");
static_assert(sizeof(decltype(ExternalData::isXYZAudioData)) == 4, "SNEX ABI mismatch: ExternalData::isXYZAudioData size");
static_assert(offsetof(ExternalData, data) == 16, "SNEX ABI mismatch: ExternalData::data offset");
static_assert(sizeof(decltype(ExternalData::data)) == 8, "SNEX ABI mismatch: ExternalData::data size");
static_assert(offsetof(ExternalData, obj) == 24, "SNEX ABI mismatch: ExternalData::obj offset");
static_assert(sizeof(decltype(ExternalData::obj)) == 8, "SNEX ABI mismatch: ExternalData::obj size");
static_assert(offsetof(ExternalData, sampleRate) == 32, "SNEX ABI mismatch: ExternalData::sampleRate offset");
static_assert(sizeof(decltype(ExternalData::sampleRate)) == 8, "SNEX ABI mismatch: ExternalData::sampleRate size");

#endif
