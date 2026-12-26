/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace snex
{

struct MultiBackendFactory : public SnexCallableObjectBase::Factory
{
	MultiBackendFactory() = default;
	void registerTypes() override;

	/** Optionally compile in-memory source while retaining the original URI and instance ID. */
	void setBackend(const Identifier& backend, const String& source = {})
	{
		selectedBackend = backend;
		sourceOverride = source;
		rebuild();
	}

	Identifier getFactoryId() const override { return selectedBackend; }

	struct Collection
	{
		std::map<Identifier, Result> finalise(const SnexCallableObjectBase::RuntimeCallableList& callables, bool initialiseScriptnode=false);

		std::map<Identifier, Result> getBackendErrors() const;

		std::map<Identifier, SnexCallableObjectBase::Ptr> backends;
		std::map<Identifier, Result> finalisationErrors;
	};

	static Collection createForAllBackends(const SnexCallableObjectBase::CreateData& cd, SnexCallableObjectBase::Factory* frontendFactory = nullptr);

	Identifier selectedBackend;

private:

	String sourceOverride;
	struct SessionCreator;
	struct SnobCreator;
	struct ErrorReporter;
};

} // namespace snex
