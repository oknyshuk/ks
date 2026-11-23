#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

#include "shaderapi/ishaderapi.h"
#include "datacache/idatacache.h"
#include "locald3dtypes.h"
#include "materialsystem/shader_vcs_version.h"
import std;
import ks.tier1.intern_pool;

// uncomment to get dynamic compilation for HLSL shaders
// **IMPORTANT**: if you are trying to use DYNAMIC_SHADER_COMPILE in a RELEASE build, you *must* modify the .vpc file to re-enable the /FC compiler option, otherwise the __FILE__ macro won't work properly in
// GetShaderSourcePath() and shader files won't be found.
//#define DYNAMIC_SHADER_COMPILE

// uncomment to get spew about what combos are being compiled.
//#define DYNAMIC_SHADER_COMPILE_VERBOSE

// uncomment to hide combos that are 0 (requires VERBOSE above)
//#define DYNAMIC_SHADER_COMPILE_THIN

// Uncomment to use remoteshadercompiler.exe as a shader compile server
// Must also set mat_remoteshadercompile to remote shader compile machine name
//#define REMOTE_DYNAMIC_SHADER_COMPILE

// uncomment and fill in with a path to use a specific set of shader source files. Meant for network use.
//		PC path format is of style "\\\\somemachine\\sourcetreeshare\\materialsystem\\stdshaders"
//		Mac path format is of style "/Volumes/jasonm/portal2/staging/src/materialsystem/stdshaders"
//		Linux path format is of style "/home/mariod/p4/csgo/trunk/src/materialsystem/stdshaders"
//		Xbox is not supported. Xbox's ability to see PC is not supported by XDK in Vista.
//#define DYNAMIC_SHADER_COMPILE_CUSTOM_PATH "/Volumes/Data/p4/csgo/staging/src/materialsystem/stdshaders"

//#define SHADER_COMBO_SPEW_VERBOSE 1

// uncomment to get disassembled (asm) shader code in your game dir as *.asm
//#define DYNAMIC_SHADER_COMPILE_WRITE_ASSEMBLY

// uncomment to get disassembled (asm) shader code in your game dir as *.asm
//#define WRITE_ASSEMBLY

constexpr auto MAX_SHADER_HISTORY = 16;

// cache redundant i/o fetched components of the vcs files
struct ShaderFileCache_t
{
	std::string_view	m_Name;			// views into m_ShaderSymbolTable
	std::string_view	m_Filename;
	ShaderHeader_t		m_Header;
	bool				m_bVertexShader;

	// valid for diff version only - contains the microcode used as the reference for diff algorithm
	std::vector< std::byte >	m_ReferenceCombo;

	// valid for ver5 only - contains the directory
	std::vector< StaticComboRecord_t >	m_StaticComboRecords;
	std::vector< StaticComboAliasRecord_t > m_StaticComboDupRecords;

	ShaderFileCache_t()
	{
		// invalid until version established
		m_Header.m_nVersion = 0;
	}

	bool IsValid() const
	{
		return m_Header.m_nVersion != 0;
	}

	bool IsOldVersion() const
	{
		return m_Header.m_nVersion < 5;
	}

	int IsVersion6() const
	{
		return ( m_Header.m_nVersion == 6 );
	}

	int FindCombo( uint32 nStaticComboID );

	bool operator==( const ShaderFileCache_t& a ) const
	{
		return m_Name.data() == a.m_Name.data() && m_bVertexShader == a.m_bVertexShader;
	}
};


//-----------------------------------------------------------------------------
// Vertex + pixel shader manager
//-----------------------------------------------------------------------------
class IShaderManager
{
public:
	IShaderManager();
	~IShaderManager();

	void				Init();
	void				Shutdown();
	// Sets which dynamic version of the vertex + pixel shader to use
	void				SetVertexShaderIndex( int vshIndex ) { m_nVertexShaderIndex = vshIndex; }
	void				SetPixelShaderIndex( int pshIndex ) { m_nPixelShaderIndex = pshIndex; }
	IShaderBuffer		*CompileShader( const char *pProgram, std::size_t nBufLen, const char *pShaderVersion );
	VertexShaderHandle_t CreateVertexShader( IShaderBuffer* pShaderBuffer );
	void				DestroyVertexShader( VertexShaderHandle_t hShader );
	PixelShaderHandle_t CreatePixelShader( IShaderBuffer* pShaderBuffer );
	void				DestroyPixelShader( PixelShaderHandle_t hShader );
	VertexShader_t		CreateVertexShader( const char *pVertexShaderFile, int nStaticVshIndex = 0, char *debugLabel = nullptr );
	PixelShader_t		CreatePixelShader( const char *pPixelShaderFile, int nStaticPshIndex = 0, char *debugLabel = nullptr );
	void				SetVertexShader( VertexShader_t shader );
	void				SetPixelShader( PixelShader_t shader );
	void				BindVertexShader( VertexShaderHandle_t shader );
	void				BindPixelShader( PixelShaderHandle_t shader );
	void				*GetCurrentVertexShader();
	void				*GetCurrentPixelShader();
	void				ResetShaderState();
	void				FlushShaders();
	void				ClearVertexAndPixelShaderRefCounts();
	void				PurgeUnusedVertexAndPixelShaders();
	void						SpewVertexAndPixelShaders();
	const char					*GetActiveVertexShaderName();
	const char					*GetActivePixelShaderName();
	bool						CreateDynamicCombos_Ver4( void *pContext, uint8 *pComboBuffer );
	bool						CreateDynamicCombos_Ver5( void *pContext, uint8 *pComboBuffer, char *debugLabel = nullptr );


	HardwareShader_t	GetVertexShader( VertexShader_t vs, int dynIdx );
	HardwareShader_t	GetPixelShader( PixelShader_t ps, int dynIdx );

	// Destroys all shaders
	void						DestroyAllShaders();

	void				AddShaderComboInformation( const ShaderComboSemantics_t *pSemantics );

	void SetPixelShaderState_Internal( HardwareShader_t shader, DataCacheHandle_t hCachedShader  );
	void SetVertexShaderState_Internal( HardwareShader_t shader, DataCacheHandle_t hCachedShader );


private:
	struct ShaderStaticCombos_t
	{
		int					m_nCount;
		int					m_nNumDynamicCombosAfterSkips;

		HardwareShader_t	*m_pHardwareShaders;
		struct ShaderCreationData_t
		{
			std::vector< uint8 > 	ByteCode;
			uint32 				iCentroidMask;
		};

		ShaderCreationData_t *m_pCreationData;
	};
	
	struct ShaderLookup_t
	{
		std::string_view		m_Name;			// view into m_ShaderSymbolTable
		int						m_nStaticIndex;
		ShaderStaticCombos_t	m_ShaderStaticCombos;
		DWORD					m_Flags;
		int						m_nRefCount;
		ShaderFileCache_t		*m_pShaderFileCache;

		// for queued loading, bias an aligned optimal buffer forward to correct location
		int						m_nDataOffset;

		// diff version, valid during load only
		ShaderDictionaryEntry_t	*m_pComboDictionary;

		ShaderLookup_t()
		{
			m_Flags = 0;
			m_nRefCount = 0;
			m_ShaderStaticCombos.m_nCount = 0;
			m_ShaderStaticCombos.m_pHardwareShaders = 0;
			m_ShaderStaticCombos.m_pCreationData = 0;
			m_ShaderStaticCombos.m_nNumDynamicCombosAfterSkips = 0;
			m_pComboDictionary = nullptr;
		}
		void IncRefCount()
		{
			m_nRefCount++;
		}
		bool operator==( const ShaderLookup_t& a ) const
		{
			return m_Name.data() == a.m_Name.data() && m_nStaticIndex == a.m_nStaticIndex;
		}
	};

private:
	void					CreateStaticShaders();
	void					DestroyStaticShaders();

	// The low-level dx call to set the vertex shader state
	inline void				SetVertexShaderState( HardwareShader_t shader, DataCacheHandle_t hCachedShader = DC_INVALID_HANDLE )
	{
		if ( m_HardwareVertexShader != shader )
		{
			SetVertexShaderState_Internal( shader, hCachedShader );
		}
	}

	// The low-level dx call to set the pixel shader state
	inline void				SetPixelShaderState( HardwareShader_t shader, DataCacheHandle_t hCachedShader = DC_INVALID_HANDLE )
	{
		if ( m_HardwarePixelShader != shader )
		{
			SetPixelShaderState_Internal( shader, hCachedShader );
		}
	}

	typedef std::list< ShaderLookup_t > ShaderDict_t;

	// VertexShader_t/PixelShader_t handles are the addresses of dictionary entries
	static ShaderLookup_t	&ShaderLookup( intp hShader ) { return *(ShaderLookup_t *)hShader; }
	static intp				ShaderHandle( ShaderLookup_t &lookup ) { return (intp)&lookup; }

	// Destroy a particular vertex shader; returns the next entry
	ShaderDict_t::iterator	DestroyVertexShader( ShaderDict_t::iterator shader );
	// Destroy a particular pixel shader; returns the next entry
	ShaderDict_t::iterator	DestroyPixelShader( ShaderDict_t::iterator shader );

	bool					LoadAndCreateShaders( ShaderLookup_t &lookup, bool bVertexShader, char *debugLabel = nullptr );
	bool					DoesShaderCRCMatchSourceCode( const char *pFileName, uint32 crc32, uint32 &sourceCRC );
	FileHandle_t			OpenFileAndLoadHeader( const char *pFileName, ShaderHeader_t *pHeader );

	void					DisassembleShader( ShaderLookup_t *pLookup, int dynamicCombo, uint8 *pByteCode );
	void					WriteTranslatedFile( ShaderLookup_t *pLookup, int dynamicCombo, char *pFileContents, char *pFileExtension );

	// OSX only, no-op otherwise
	void					SaveShaderCache( char *cacheName );	// query GLM pair cache for all active shader pairs and write them to disk in named file
	bool					LoadShaderCache( char *cacheName );	// read named file, establish compiled shader sets for each vertex+static and pixel+static, then link pairs as listed in table

	// The current vertex and pixel shader index
	int m_nVertexShaderIndex;
	int m_nPixelShaderIndex;

	// lists: handles point at the entries, which must not move
	ShaderDict_t m_VertexShaderDict;
	ShaderDict_t m_PixelShaderDict;

	ks::intern_pool m_ShaderSymbolTable;

	// The current vertex and pixel shader
	HardwareShader_t	m_HardwareVertexShader;
	HardwareShader_t	m_HardwarePixelShader;

	// Entries are only added or purged all at once; a deque so lookups can point at them
	std::deque< ShaderFileCache_t > m_ShaderFileCache;

	// false, creates during init.
	// true, creates on access, helps reduce d3d memory for tools, but causes i/o hitches.
	bool m_bCreateShadersOnDemand;

#if defined( _DEBUG )
	// for debugging (can't resolve UtlSym)
	// need some history because 360 d3d has rips related to sequencing
	char	vshDebugName[MAX_SHADER_HISTORY][64];
	int		vshDebugIndex;
	char	pshDebugName[MAX_SHADER_HISTORY][64];
	int		pshDebugIndex;
#endif

};

extern void DestroyAllVertexAndPixelShaders( void );
