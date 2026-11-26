#if SNEX_STATIC_CHECKS
// object definition: 

// assertions: 
static_assert(std::is_standard_layout<StereoSample>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(StereoSample) == 64, "SNEX ABI mismatch: StereoSample size");
static_assert(alignof(StereoSample) == 16, "SNEX ABI mismatch: StereoSample alignment");
static_assert(offsetof(StereoSample, rootNote) == 0, "SNEX ABI mismatch: StereoSample::rootNote offset");
static_assert(sizeof(decltype(StereoSample::rootNote)) == 8, "SNEX ABI mismatch: StereoSample::rootNote size");
static_assert(offsetof(StereoSample, noteNumber) == 8, "SNEX ABI mismatch: StereoSample::noteNumber offset");
static_assert(sizeof(decltype(StereoSample::noteNumber)) == 8, "SNEX ABI mismatch: StereoSample::noteNumber size");
static_assert(offsetof(StereoSample, loopRange) == 16, "SNEX ABI mismatch: StereoSample::loopRange offset");
static_assert(sizeof(decltype(StereoSample::loopRange)) == 8, "SNEX ABI mismatch: StereoSample::loopRange size");
static_assert(offsetof(StereoSample, velocity) == 24, "SNEX ABI mismatch: StereoSample::velocity offset");
static_assert(sizeof(decltype(StereoSample::velocity)) == 4, "SNEX ABI mismatch: StereoSample::velocity size");
static_assert(offsetof(StereoSample, roundRobin) == 28, "SNEX ABI mismatch: StereoSample::roundRobin offset");
static_assert(sizeof(decltype(StereoSample::roundRobin)) == 4, "SNEX ABI mismatch: StereoSample::roundRobin size");
static_assert(offsetof(StereoSample, data) == 32, "SNEX ABI mismatch: StereoSample::data offset");
static_assert(sizeof(decltype(StereoSample::data)) == 32, "SNEX ABI mismatch: StereoSample::data size");

#endif
