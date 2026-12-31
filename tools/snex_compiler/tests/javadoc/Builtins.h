// Hizywizard input only. These declarations are registered by the Debug CLI test.
/** @class TestMath
 *  Arithmetic.
 *  @param N: Count.
 *  @member value: Shared field.
 */
/** @field TestMath.value
 *  @internal
 *  Exact field.
 */
/** @method TestMath.add
 *  Shared
 *  addition.
 *  @param a: First
 *  operand.
 *  @param b: Second operand.
 *  @returns The sum.
 *  @hint Shared hint.
 *  @see TestMath.value
 */
/** @method TestMath.add(float, float)
 *  @internal
 *  Float addition.
 *  @param a: Float operand.
 *  @warning Float warning.
 */
/** @node test.gain
 *  Applies gain.
 *
 *  Operates in place.
 *  @param Gain: Gain in decibels.
 *  @output Gain: Output signal.
 *  @callback prepare: Initialise gain.
 *  @warning Avoid clipping.
 *  @hint Level: Start at unity.
 *  @tags gain, level
 *  @example `test.gain[Gain:0]`
 */
/** @node test.forward
 *  @see test.undocumented
 */
/** @node test.invalid
 *  @param Missing: No such parameter.
 */
/** @class Broken
 *  @member typo: Unknown member.
 */
/** @method Ambiguous.call(float)
 *  First.
 */
/** @method Ambiguous.call( float )
 *  Second.
 */
/** @namespace NamespaceTest
 *  Namespace help.
 */
/** @class BadLink
 *  @see Missing.symbol
 */
