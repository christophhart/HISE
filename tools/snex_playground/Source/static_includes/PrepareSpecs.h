#if SNEX_STATIC_CHECKS
// object definition: 

// assertions: 
static_assert(std::is_standard_layout<PrepareSpecs>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(PrepareSpecs) == 24, "SNEX ABI mismatch: PrepareSpecs size");
static_assert(alignof(PrepareSpecs) == 8, "SNEX ABI mismatch: PrepareSpecs alignment");
static_assert(offsetof(PrepareSpecs, sampleRate) == 0, "SNEX ABI mismatch: PrepareSpecs::sampleRate offset");
static_assert(sizeof(decltype(PrepareSpecs::sampleRate)) == 8, "SNEX ABI mismatch: PrepareSpecs::sampleRate size");
static_assert(offsetof(PrepareSpecs, blockSize) == 8, "SNEX ABI mismatch: PrepareSpecs::blockSize offset");
static_assert(sizeof(decltype(PrepareSpecs::blockSize)) == 4, "SNEX ABI mismatch: PrepareSpecs::blockSize size");
static_assert(offsetof(PrepareSpecs, numChannels) == 12, "SNEX ABI mismatch: PrepareSpecs::numChannels offset");
static_assert(sizeof(decltype(PrepareSpecs::numChannels)) == 4, "SNEX ABI mismatch: PrepareSpecs::numChannels size");
static_assert(offsetof(PrepareSpecs, voiceIndex) == 16, "SNEX ABI mismatch: PrepareSpecs::voiceIndex offset");
static_assert(sizeof(decltype(PrepareSpecs::voiceIndex)) == 8, "SNEX ABI mismatch: PrepareSpecs::voiceIndex size");

#endif
