/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND
namespace snex
{
namespace jit
{
class Compiler;
}
} // namespace snex
#endif

namespace snex
{
namespace mir
{
using namespace juce;
using namespace hise;

/** Describes the built-in function needed for one SNEX array-index operation.

    A request selects wrapping or clamping, the coordinate type, and whether access
    returns an element address or an interpolated value. Normalised coordinates are
    scaled to the buffer's range; unscaled coordinates already count samples.

    Only the supported wrapped/clamped operations with CheckOnAssign=false can be
    created. A fixed-size span may use a fitting static bound or its own capacity;
    a dyn view must obtain its bound from the view's current length.

    Requests contain configuration, not executable code. The loader selects code
    from the built-in library instead of accepting an expanded implementation from
    a saved program. Describing an operation does not prove its buffer is still alive.
*/
struct IndexHelperRequest
{
	enum class Policy
	{
		Wrapped,
		Clamped
	};
	enum class Shape
	{
		Integer,
		Unscaled,
		Normalised,
		LerpUnscaled,
		LerpNormalised,
		HermiteUnscaled,
		HermiteNormalised
	};
	enum class Object
	{
		Span,
		Dyn
	};

	/** Returns true for linear or Hermite interpolation, which produces a value rather than an element address. */
	bool isInterpolating() const;
	/** Returns the name of the built-in code template selected by this configuration.
	    Numeric bounds, element stride and frame width are not part of this template name.
	    This does not check whether the request is valid; IndexHelperCatalog::instantiate()
	    performs that check.
	*/
	String getCatalogKey() const;
	/** Returns a key that also distinguishes numeric bounds, stride and logical frame width.
	    Unlike getCatalogKey(), this distinguishes fully configured supported operations.
	    Only use it after checking the request; it is not a substitute for validation.
	*/
	String getSpecializationKey() const;
	/** Returns the MIR function name to use for a helper assigned the given ID.
	    Give each different helper in one program a distinct ID. Numeric configuration
	    values are not encoded in this name, so reusing an ID can create a name collision.
	*/
	String getMirLabel(unsigned int id) const;
	/** Returns true if both requests describe the same operation and all of its numeric settings.
	    This is used to reuse a helper when several accesses need identical code.
	*/
	bool operator==(const IndexHelperRequest& other) const;

	Policy policy = Policy::Wrapped;
	Shape shape = Shape::Integer;
	Object object = Object::Span;
	Types::ID indexScalar = Types::ID::Integer;
	Types::ID elementScalar = Types::ID::Void; // Void for address-returning helpers.
	/** Byte distance between adjacent buffer elements, including padding between frames. */
	int elementSize = 0;
	/** Logical samples per output frame; zero selects a scalar or address result.
	    This differs from stride: three and four floats can both occupy a 16-byte frame.
	*/
	int frameElements = 0;
	/** Positive for a compile-time index bound; zero reads the container's length. */
	int indexLimit = 0;
	/** Capacity of a fixed span when indexLimit is zero; zero for other configurations. */
	int objectLimit = 0;
	bool checkOnAssign = false;
};

/** Describes the actual buffer and index types at one array access.

    The compiler derives these facts from the operands, independently of the helper
    request. validateIndexHelperUse() compares the two so an operation cannot claim
    a different stride, frame width, precision or static capacity.

    These are type/layout facts, not live buffer contents. They do not establish
    that a pointer is valid or that a dynamic view currently contains any samples.
*/
struct IndexHelperUse
{
	IndexHelperRequest::Policy policy = IndexHelperRequest::Policy::Wrapped;
	IndexHelperRequest::Shape shape = IndexHelperRequest::Shape::Integer;
	int indexLimit = 0;
	bool checkOnAssign = false;
	IndexHelperRequest::Object object = IndexHelperRequest::Object::Span;
	Types::ID indexScalar = Types::ID::Integer;
	Types::ID elementScalar = Types::ID::Void;
	int elementSize = 0;
	int frameElements = 0;
	int spanCapacity = 0;
	int indexStorageSize = 0;
	int indexValueOffset = 0;
};

/** Checks that a helper request is supported and matches the supplied operand descriptions.

    Returns a failure if the policies, scalar types, frame dimensions or index storage
    disagree, or a static bound does not fit the span. Dynamic views may not claim
    static index bounds or a fixed capacity.

    This does not inspect a buffer pointer or an index value. The caller must still
    provide valid storage and a nonempty dynamic view when executing the operation.
*/
Result validateIndexHelperUse(const IndexHelperRequest& request, const IndexHelperUse& use);

/** Code for one index helper, generated from the built-in library.

    fragment contains MIR function and prototype definitions, but no enclosing module
    or import/export declarations. label names the callable function. imports lists
    external function names the enclosing module must make available.

    The strings own their contents and remain valid after the catalog that created
    them is destroyed. They are not code supplied by a saved program.
*/
struct IndexHelperCode
{
	String label;
	String fragment;
	StringArray imports;
};

/** Creates MIR index functions from the compressed library included in the application.

    Reuse one instance while converting a program so repeated requests can share the
    decoded templates. Only requested templates are decompressed. The object owns its
    cache and must not be used concurrently by multiple conversions.

    Unsupported requests fail; they never select code supplied by a saved program.
*/
class IndexHelperCatalog
{
public:
	/** Creates an empty cache. No helper text is decompressed until instantiate() is called. */
	IndexHelperCatalog();
	/** Releases the cache and decoder. Previously returned IndexHelperCode objects remain usable. */
	~IndexHelperCatalog();

	/** Returns an owned copy of the dictionary embedded in this application's catalog.

	    Offline packaging reuses these exact bytes when compressing regenerated helpers;
	    changing the helper sources does not retrain or replace the dictionary. This
	    allocates memory and must not be called from audio processing code.
	*/
	static MemoryBlock getDictionaryData();

	/** Creates code for the requested array access or interpolation function.

	    id must be unique for each different helper in the enclosing program and less than
	    4096. output is replaced only on success. A failure reports an unsupported request
	    or invalid built-in data; there is no fallback to another implementation.

	    Address and scalar-result functions take buffer/index pointers. A frame-result
	    function takes output/buffer/index pointers and writes its logical sample lanes
	    into caller-provided frame storage. Its input stride includes frame padding.

	    This may allocate and decompress data, so call it during compilation/loading,
	    not from audio processing code.
	*/
	Result instantiate(const IndexHelperRequest& request, unsigned int id, IndexHelperCode& output);

private:
	struct State;
	std::unique_ptr<State> state;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IndexHelperCatalog)
};

/** Creates one helper using a temporary IndexHelperCatalog.
    Has the same request, ID and failure rules as IndexHelperCatalog::instantiate().
    For several helpers, reuse a catalog instance to avoid rebuilding its decoder/cache.
*/
Result instantiateIndexHelper(const IndexHelperRequest& request, unsigned int id, IndexHelperCode& output);

#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND
struct LoweringInput;
/** Replaces compiled SNEX index-access implementations with requests for built-in helpers.

    Uses the compiler's actual operand types to check each access. If any index policy
    or result shape is unsupported, the whole conversion fails; the expanded index code
    is never kept as a fallback. Identical valid requests may share one helper.

    compiler must be the compiler that produced source. source must not already contain
    helper requests. It is not modified, and output is replaced only on success.
    This step requires the full compiler and runs before saving a portable program.
*/
Result extractCompilerIndexHelpers(jit::Compiler& compiler, const LoweringInput& source, LoweringInput& output);
#endif
} // namespace mir
} // namespace snex
