#pragma once
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// Installs the RmlUi system/file/render adapters (defined in ks.rmlui-adapter.cpp).
void RocketInstallRmlInterfaces();

#include <memory>
#include <functional>

namespace Rml
{
class Event;
class EventListener;
}

// Adapts a callable to Rml::EventListener (the only virtual class involved is
// defined in ks.rmlui-adapter.cpp). Owners keep a RocketEventHook by value and
// pass listener() to Element::AddEventListener / RemoveEventListener.
class RocketEventHook
{
public:
	explicit RocketEventHook( std::move_only_function<void( Rml::Event & )> fn );
	~RocketEventHook();
	RocketEventHook( const RocketEventHook & ) = delete;
	RocketEventHook &operator=( const RocketEventHook & ) = delete;

	Rml::EventListener *listener() const noexcept;

private:
	struct Impl;
	std::unique_ptr<Impl> m_impl;
};
