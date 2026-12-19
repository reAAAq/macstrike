#include "shaderlib/cshader.h"
class cs_grass_vs30_Static_Index
{
private:
	int m_nWORLDSPACETYPE;
	int m_nWORLDSPACETINT;
	int m_nWORLDSPACEBURN;
	int m_nWORLDSPACEZONE;
	int m_nDOPIXELFOG;
public:
	void SetWORLDSPACETYPE( int i ) { Assert( i >= 0 && i <= 1 ); m_nWORLDSPACETYPE = i; }
	void SetWORLDSPACETYPE( bool i ) { m_nWORLDSPACETYPE = i ? 1 : 0; }
	void SetWORLDSPACETINT( int i ) { Assert( i >= 0 && i <= 1 ); m_nWORLDSPACETINT = i; }
	void SetWORLDSPACETINT( bool i ) { m_nWORLDSPACETINT = i ? 1 : 0; }
	void SetWORLDSPACEBURN( int i ) { Assert( i >= 0 && i <= 1 ); m_nWORLDSPACEBURN = i; }
	void SetWORLDSPACEBURN( bool i ) { m_nWORLDSPACEBURN = i ? 1 : 0; }
	void SetWORLDSPACEZONE( int i ) { Assert( i >= 0 && i <= 1 ); m_nWORLDSPACEZONE = i; }
	void SetWORLDSPACEZONE( bool i ) { m_nWORLDSPACEZONE = i ? 1 : 0; }
	void SetDOPIXELFOG( int i ) { Assert( i >= 0 && i <= 1 ); m_nDOPIXELFOG = i; }
	void SetDOPIXELFOG( bool i ) { m_nDOPIXELFOG = i ? 1 : 0; }

	cs_grass_vs30_Static_Index( IShaderShadow *pShaderShadow, IMaterialVar **params )
	{
		m_nWORLDSPACETYPE = 0;
		m_nWORLDSPACETINT = 0;
		m_nWORLDSPACEBURN = 0;
		m_nWORLDSPACEZONE = 0;
		m_nDOPIXELFOG = 1;
	}
	int GetIndex()
	{
		return ( 28 * m_nWORLDSPACETYPE ) + ( 56 * m_nWORLDSPACETINT ) + ( 112 * m_nWORLDSPACEBURN ) + ( 224 * m_nWORLDSPACEZONE ) + ( 448 * m_nDOPIXELFOG ) + 0;
	}
};
#define shaderStaticTest_cs_grass_vs30 0

class cs_grass_vs30_Dynamic_Index
{
private:
	int m_nDZONE;
	int m_nNUM_DYN;
	int m_nDOWATERFOG;
public:
	void SetDZONE( int i ) { Assert( i >= 0 && i <= 1 ); m_nDZONE = i; }
	void SetDZONE( bool i ) { m_nDZONE = i ? 1 : 0; }
	void SetNUM_DYN( int i ) { Assert( i >= 0 && i <= 6 ); m_nNUM_DYN = i; }
	void SetDOWATERFOG( int i ) { Assert( i >= 0 && i <= 1 ); m_nDOWATERFOG = i; }
	void SetDOWATERFOG( bool i ) { m_nDOWATERFOG = i ? 1 : 0; }

	cs_grass_vs30_Dynamic_Index( IShaderDynamicAPI *pShaderAPI )
	{
		m_nDZONE = 0;
		m_nNUM_DYN = 0;
		m_nDOWATERFOG = ( pShaderAPI->GetSceneFogMode() == MATERIAL_FOG_LINEAR_BELOW_FOG_Z ) ? 1 : 0;
	}
	int GetIndex()
	{
		return ( 1 * m_nDZONE ) + ( 2 * m_nNUM_DYN ) + ( 14 * m_nDOWATERFOG ) + 0;
	}
};
#define shaderDynamicTest_cs_grass_vs30 0

static const ShaderComboInformation_t s_DynamicComboArray_cs_grass_vs30[3] =
{
	{ "DZONE", 0, 1 },
	{ "NUM_DYN", 0, 6 },
	{ "DOWATERFOG", 0, 1 },
};

static const ShaderComboInformation_t s_StaticComboArray_cs_grass_vs30[5] =
{
	{ "WORLDSPACETYPE", 0, 1 },
	{ "WORLDSPACETINT", 0, 1 },
	{ "WORLDSPACEBURN", 0, 1 },
	{ "WORLDSPACEZONE", 0, 1 },
	{ "DOPIXELFOG", 0, 1 },
};

static const ShaderComboSemantics_t cs_grass_vs30_combos =
{
	"cs_grass_vs30", s_DynamicComboArray_cs_grass_vs30, 3, s_StaticComboArray_cs_grass_vs30, 5
};

class ConstructMe_cs_grass_vs30
{
public:
	ConstructMe_cs_grass_vs30()
	{
		GetShaderDLL()->AddShaderComboInformation( &cs_grass_vs30_combos );
	}
};

static ConstructMe_cs_grass_vs30 s_ConstructMe_cs_grass_vs30;
