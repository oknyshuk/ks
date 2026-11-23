// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The only translation unit that implements RmlUi's virtual system/file/render
// interfaces. Each adapter forwards to the vtable-free
// concrete singleton in rocketui/.

#include "rocketfilesystem.h"
#include "rocketrender.h"
#include "rocketsystem.h"

#include "rocketui_adapter.h"

namespace
{

class SystemAdapter final : public Rml::SystemInterface
{
public:
	double GetElapsedTime() override { return RocketSystem::m_Instance.GetElapsedTime(); }
	bool LogMessage( Rml::Log::Type type, const Rml::String &message ) override { return RocketSystem::m_Instance.LogMessage( type, message ); }
	void SetMouseCursor( const Rml::String &cursor_name ) override { RocketSystem::m_Instance.SetMouseCursor( cursor_name ); }
	void SetClipboardText( const Rml::String &text ) override { RocketSystem::m_Instance.SetClipboardText( text ); }
	void GetClipboardText( Rml::String &text ) override { RocketSystem::m_Instance.GetClipboardText( text ); }
};

class FileAdapter final : public Rml::FileInterface
{
public:
	Rml::FileHandle Open( const Rml::String &path ) override { return RocketFileSystem::m_Instance.Open( path ); }
	void Close( Rml::FileHandle file ) override { RocketFileSystem::m_Instance.Close( file ); }
	size_t Read( void *buffer, size_t size, Rml::FileHandle file ) override { return RocketFileSystem::m_Instance.Read( buffer, size, file ); }
	bool Seek( Rml::FileHandle file, long offset, int origin ) override { return RocketFileSystem::m_Instance.Seek( file, offset, origin ); }
	size_t Tell( Rml::FileHandle file ) override { return RocketFileSystem::m_Instance.Tell( file ); }
	size_t Length( Rml::FileHandle file ) override { return RocketFileSystem::m_Instance.Length( file ); }
};

class RenderAdapter final : public Rml::RenderInterface
{
public:
	Rml::CompiledGeometryHandle CompileGeometry( Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices ) override
	{
		return RocketRenderD3D9::m_Instance.CompileGeometry( vertices, indices );
	}
	void RenderGeometry( Rml::CompiledGeometryHandle handle, Rml::Vector2f translation, Rml::TextureHandle texture ) override
	{
		RocketRenderD3D9::m_Instance.RenderGeometry( handle, translation, texture );
	}
	void ReleaseGeometry( Rml::CompiledGeometryHandle geometry ) override { RocketRenderD3D9::m_Instance.ReleaseGeometry( geometry ); }
	Rml::TextureHandle LoadTexture( Rml::Vector2i &texture_dimensions, const Rml::String &source ) override
	{
		return RocketRenderD3D9::m_Instance.LoadTexture( texture_dimensions, source );
	}
	Rml::TextureHandle GenerateTexture( Rml::Span<const Rml::byte> source_data, Rml::Vector2i source_dimensions ) override
	{
		return RocketRenderD3D9::m_Instance.GenerateTexture( source_data, source_dimensions );
	}
	void ReleaseTexture( Rml::TextureHandle texture_handle ) override { RocketRenderD3D9::m_Instance.ReleaseTexture( texture_handle ); }
	void EnableScissorRegion( bool enable ) override { RocketRenderD3D9::m_Instance.EnableScissorRegion( enable ); }
	void SetScissorRegion( Rml::Rectanglei region ) override { RocketRenderD3D9::m_Instance.SetScissorRegion( region ); }
	void EnableClipMask( bool enable ) override { RocketRenderD3D9::m_Instance.EnableClipMask( enable ); }
	void RenderToClipMask( Rml::ClipMaskOperation operation, Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation ) override
	{
		RocketRenderD3D9::m_Instance.RenderToClipMask( operation, geometry, translation );
	}
	void SetTransform( const Rml::Matrix4f *transform ) override { RocketRenderD3D9::m_Instance.SetTransform( transform ); }
};

class EventAdapter : public Rml::EventListener
{
public:
	explicit EventAdapter( std::move_only_function<void( Rml::Event & )> fn ) : m_fn( std::move( fn ) ) {}
	void ProcessEvent( Rml::Event &event ) override { m_fn( event ); }

private:
	std::move_only_function<void( Rml::Event & )> m_fn;
};

SystemAdapter s_system;
FileAdapter s_file;
RenderAdapter s_render;

} // namespace

struct RocketEventHook::Impl : EventAdapter
{
	using EventAdapter::EventAdapter;
};

RocketEventHook::RocketEventHook( std::move_only_function<void( Rml::Event & )> fn ) : m_impl( std::make_unique<Impl>( std::move( fn ) ) ) {}
RocketEventHook::~RocketEventHook() = default;
Rml::EventListener *RocketEventHook::listener() const noexcept { return m_impl.get(); }

void RocketInstallRmlInterfaces()
{
	Rml::SetFileInterface( &s_file );
	Rml::SetRenderInterface( &s_render );
	Rml::SetSystemInterface( &s_system );
}
