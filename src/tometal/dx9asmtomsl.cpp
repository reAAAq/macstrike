//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// dx9asmtomsl.cpp - DirectX 9 SM2.0 / SM3.0 Bytecode -> Metal Shading Language (MSL 2.4)
//
//===================================================================================
#include "dx9asmtomsl.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <algorithm>
#include <vector>
#include <sstream>

//-----------------------------------------------------------------------------
// Standard D3D9 Shader Bytecode Token Definitions (standalone, zero GL deps)
//-----------------------------------------------------------------------------
namespace d3d9tok
{
	static constexpr uint32_t OPCODE_MASK = 0x0000FFFFu;
	static constexpr uint32_t INSTLENGTH_MASK = 0x0F000000u;
	static constexpr uint32_t INSTLENGTH_SHIFT = 24;
	static constexpr uint32_t SPECIFIC_MASK = 0x00FF0000u;
	static constexpr uint32_t SPECIFIC_SHIFT = 16;

	static constexpr uint32_t COMMENT_SIZE_MASK = 0x7FFF0000u;
	static constexpr uint32_t COMMENT_SIZE_SHIFT = 16;

	// IFC and BREAKC use the low three opcode-specific control bits.
	static constexpr uint32_t COMPARISON_SHIFT = SPECIFIC_SHIFT;
	static constexpr uint32_t COMPARISON_MASK = 0x7u << COMPARISON_SHIFT;

	static constexpr uint32_t REGNUM_MASK = 0x000007FFu;
	static constexpr uint32_t REGTYPE_MASK = 0x70000000u;
	static constexpr uint32_t REGTYPE_SHIFT = 28;
	static constexpr uint32_t REGTYPE_MASK2 = 0x00001800u;
	static constexpr uint32_t REGTYPE_SHIFT2 = 8;

	static constexpr uint32_t ADDRMODE_RELATIVE = ( 1u << 13 );

	static constexpr uint32_t WRITEMASK_0 = 0x00010000u;
	static constexpr uint32_t WRITEMASK_1 = 0x00020000u;
	static constexpr uint32_t WRITEMASK_2 = 0x00040000u;
	static constexpr uint32_t WRITEMASK_3 = 0x00080000u;
	static constexpr uint32_t WRITEMASK_ALL = 0x000F0000u;

	static constexpr uint32_t DSTMOD_SATURATE = 0x00100000u;

	static constexpr uint32_t SRCMOD_MASK = 0x0F000000u;
	static constexpr uint32_t SRCMOD_NONE = 0x00000000u;
	static constexpr uint32_t SRCMOD_NEG  = 0x01000000u;
	static constexpr uint32_t SRCMOD_BIAS = 0x02000000u;
	static constexpr uint32_t SRCMOD_BIASNEG = 0x03000000u;
	static constexpr uint32_t SRCMOD_SIGN = 0x04000000u;
	static constexpr uint32_t SRCMOD_SIGNNEG = 0x05000000u;
	static constexpr uint32_t SRCMOD_COMP = 0x06000000u;
	static constexpr uint32_t SRCMOD_X2   = 0x07000000u;
	static constexpr uint32_t SRCMOD_X2NEG = 0x08000000u;
	static constexpr uint32_t SRCMOD_ABS  = 0x0B000000u;
	static constexpr uint32_t SRCMOD_ABSNEG = 0x0C000000u;
	static constexpr uint32_t SRCMOD_NOT  = 0x0D000000u;

	static constexpr uint32_t SWIZZLE_MASK = 0x00FF0000u;
	static constexpr uint32_t SWIZZLE_SHIFT = 16;

	static constexpr uint32_t DCL_USAGE_MASK = 0x0000001Fu;
	static constexpr uint32_t DCL_USAGEINDEX_MASK = 0x000F0000u;
	static constexpr uint32_t DCL_USAGEINDEX_SHIFT = 16;
	static constexpr uint32_t TEXTURETYPE_MASK = 0x78000000u;
	static constexpr uint32_t STT_CUBE   = ( 3u << 27 );
	static constexpr uint32_t STT_VOLUME = ( 4u << 27 );

	static constexpr uint32_t TEXLD_PROJECT = 1u;
	static constexpr uint32_t TEXLD_BIAS    = 2u;

	// Opcodes
	enum Op : uint32_t
	{
		SIO_NOP = 0,
		SIO_MOV = 1,
		SIO_ADD = 2,
		SIO_SUB = 3,
		SIO_MAD = 4,
		SIO_MUL = 5,
		SIO_RCP = 6,
		SIO_RSQ = 7,
		SIO_DP3 = 8,
		SIO_DP4 = 9,
		SIO_MIN = 10,
		SIO_MAX = 11,
		SIO_SLT = 12,
		SIO_SGE = 13,
		SIO_EXP = 14,
		SIO_LOG = 15,
		SIO_LIT = 16,
		SIO_DST = 17,
		SIO_LRP = 18,
		SIO_FRC = 19,
		SIO_M4x4 = 20,
		SIO_M4x3 = 21,
		SIO_M3x4 = 22,
		SIO_M3x3 = 23,
		SIO_M3x2 = 24,
		SIO_CALL = 25,
		SIO_CALLNZ = 26,
		SIO_LOOP = 27,
		SIO_RET = 28,
		SIO_ENDLOOP = 29,
		SIO_LABEL = 30,
		SIO_DCL = 31,
		SIO_POW = 32,
		SIO_CRS = 33,
		SIO_SGN = 34,
		SIO_ABS = 35,
		SIO_NRM = 36,
		SIO_SINCOS = 37,
		SIO_REP = 38,
		SIO_ENDREP = 39,
		SIO_IF = 40,
		SIO_IFC = 41,
		SIO_ELSE = 42,
		SIO_ENDIF = 43,
		SIO_BREAK = 44,
		SIO_BREAKC = 45,
		SIO_MOVA = 46,
		SIO_DEFB = 47,
		SIO_DEFI = 48,
		SIO_TEXCOORD = 64,
		SIO_TEXKILL = 65,
		SIO_TEX = 66,
		SIO_EXPP = 78,
		SIO_LOGP = 79,
		SIO_CND = 80,
		SIO_DEF = 81,
		SIO_CMP = 88,
		SIO_DP2ADD = 90,
		SIO_DSX = 91,
		SIO_DSY = 92,
		SIO_TEXLDD = 93,
		SIO_SETP = 94,
		SIO_TEXLDL = 95,
		SIO_BREAKP = 96,
		SIO_PHASE = 0xFFFDu,
		SIO_COMMENT = 0xFFFEu,
		SIO_END = 0xFFFFu,
	};

	// Register types
	enum RegType : uint32_t
	{
		SPR_TEMP = 0,
		SPR_INPUT = 1,
		SPR_CONST = 2,
		SPR_ADDR = 3,       // PS: SPR_TEXTURE
		SPR_RASTOUT = 4,
		SPR_ATTROUT = 5,
		SPR_TEXCRDOUT = 6,  // SM3 VS: SPR_OUTPUT
		SPR_CONSTINT = 7,
		SPR_COLOROUT = 8,
		SPR_DEPTHOUT = 9,
		SPR_SAMPLER = 10,
		SPR_CONST2 = 11,
		SPR_CONST3 = 12,
		SPR_CONST4 = 13,
		SPR_CONSTBOOL = 14,
		SPR_LOOP = 15,
		SPR_TEMPFLOAT16 = 16,
		SPR_MISCTYPE = 17,
		SPR_LABEL = 18,
		SPR_PREDICATE = 19,
	};

	// Semantic usages
	enum Usage : uint32_t
	{
		USAGE_POSITION = 0,
		USAGE_BLENDWEIGHT = 1,
		USAGE_BLENDINDICES = 2,
		USAGE_NORMAL = 3,
		USAGE_PSIZE = 4,
		USAGE_TEXCOORD = 5,
		USAGE_TANGENT = 6,
		USAGE_BINORMAL = 7,
		USAGE_TESSFACTOR = 8,
		USAGE_POSITIONT = 9,
		USAGE_COLOR = 10,
		USAGE_FOG = 11,
		USAGE_DEPTH = 12,
		USAGE_SAMPLE = 13,
	};

	static inline uint32_t GetRegType( uint32_t tok )
	{
		return ( ( tok & REGTYPE_MASK ) >> REGTYPE_SHIFT ) | ( ( tok & REGTYPE_MASK2 ) >> REGTYPE_SHIFT2 );
	}
	static inline uint32_t GetRegNum( uint32_t tok )
	{
		return tok & REGNUM_MASK;
	}
	static inline uint32_t GetMajor( uint32_t ver ) { return ( ver >> 8 ) & 0xFFu; }
	static inline uint32_t GetMinor( uint32_t ver ) { return ver & 0xFFu; }
	static inline float BitsToFloat( uint32_t u )
	{
		float f;
		memcpy( &f, &u, sizeof( f ) );
		return f;
	}
} // namespace d3d9tok

//-----------------------------------------------------------------------------
// DX9ToMSLResult
//-----------------------------------------------------------------------------
DX9ToMSLResult::DX9ToMSLResult()
	: bSuccess( false )
	, bIsVertexShader( false )
	, majorVersion( 0 )
	, minorVersion( 0 )
	, maxVertexAttribs( 0 )
	, highWaterFloat( 0 )
	, samplerMask( 0 )
	, shadowSamplerMask( 0 )
	, colorOutputMask( 0 )
	, bWritesDepth( false )
	, varyingTexCoordMask( 0 )
	, varyingColorMask( 0 )
	, bUsesClipPlanes( false )
	, bUsesAlphaTest( false )
{
	memset( vtxAttribMap, 0xBB, sizeof( vtxAttribMap ) );
	memset( samplerTypes, 0, sizeof( samplerTypes ) );
}

//-----------------------------------------------------------------------------
// Internal Translator State
//-----------------------------------------------------------------------------
namespace
{
	struct SwizzleInfo
	{
		char chars[5];
		int count; // 1..4
	};

	static const char kXYZW[4] = { 'x', 'y', 'z', 'w' };

	static std::string FmtFloat( float v )
	{
		if ( !isfinite( v ) )
		{
			return "0.0f";
		}
		char buf[64];
		snprintf( buf, sizeof( buf ), "%.9g", (double)v );
		// Ensure it parses as a float literal in MSL
		bool hasDotOrExp = false;
		for ( const char *p = buf; *p; ++p )
		{
			if ( *p == '.' || *p == 'e' || *p == 'E' )
			{
				hasDotOrExp = true;
				break;
			}
		}
		std::string s( buf );
		if ( !hasDotOrExp )
			s += ".0";
		s += "f";
		return s;
	}

	static int MaskCount( uint32_t tok )
	{
		uint32_t m = tok & d3d9tok::WRITEMASK_ALL;
		if ( m == 0 || m == d3d9tok::WRITEMASK_ALL )
			return 4;
		int c = 0;
		if ( m & d3d9tok::WRITEMASK_0 ) ++c;
		if ( m & d3d9tok::WRITEMASK_1 ) ++c;
		if ( m & d3d9tok::WRITEMASK_2 ) ++c;
		if ( m & d3d9tok::WRITEMASK_3 ) ++c;
		return c;
	}

	static std::string MaskString( uint32_t tok )
	{
		uint32_t m = tok & d3d9tok::WRITEMASK_ALL;
		if ( m == 0 || m == d3d9tok::WRITEMASK_ALL )
			return "";
		std::string s = ".";
		if ( m & d3d9tok::WRITEMASK_0 ) s += 'x';
		if ( m & d3d9tok::WRITEMASK_1 ) s += 'y';
		if ( m & d3d9tok::WRITEMASK_2 ) s += 'z';
		if ( m & d3d9tok::WRITEMASK_3 ) s += 'w';
		return s;
	}

	static std::string FloatType( int n )
	{
		switch ( n )
		{
			case 1:  return "float";
			case 2:  return "float2";
			case 3:  return "float3";
			default: return "float4";
		}
	}

	static const char *CompareOpStr( uint32_t cmp )
	{
		switch ( cmp )
		{
			case 1: return ">";
			case 2: return "==";
			case 3: return ">=";
			case 4: return "<";
			case 5: return "!=";
			case 6: return "<=";
			default: return "!=";
		}
	}

	struct MSLTranslator
	{
		const uint32_t *cur;
		const uint32_t *endGuard;
		DX9ToMSLOptions opts;
		DX9ToMSLResult &res;

		std::vector<std::string> bodyLines;
		std::vector<std::string> constDefs;
		int indent;
		int loopCounter;
		std::vector<std::string> loopVarStack;

		bool bDefinedFloat[256];
		bool bDefinedInt[16];
		int32_t defIntVal[16][4];
		bool bDefinedBool[16];
		bool bDefinedBoolVal[16];

		uint32_t tempMask;
		uint32_t vsInUsedMask;
		bool bUsesAddrReg;
		bool bUsesLoopReg;
		bool bUsesPosOut;
		bool bUsesFogOut;
		bool bUsesPSizeOut;
		bool bUsesVPos;
		bool bUsesVFace;
		bool bUsesPred;
		uint32_t predMask;
		uint32_t usedConstBoolMask;
		uint32_t usedConstIntMask;
		uint32_t usedSamplerMask;
		uint32_t samplerTypes[16];
		uint32_t declaredOutputs[32];
		uint32_t declaredInputs[32];
		int32_t vsPosOutReg;
		uint32_t vsTexCoordOutMask;
		uint32_t vsColorOutMask;
		uint32_t psColorOutMask;
		bool bWritesDepth;
		uint32_t maxFloatConstReg;
		bool bUsesAnyFloatConst;
		bool bHasError;
		uint32_t localTmpCounter;
		uint32_t usedVSAttrUsage[16];
		bool bHasVSAttr[16];

		MSLTranslator( const uint32_t *pFunc, const DX9ToMSLOptions &o, DX9ToMSLResult &r )
			: cur( pFunc )
			, endGuard( pFunc + 65536 )
			, opts( o )
			, res( r )
			, indent( 1 )
			, loopCounter( 0 )
			, tempMask( 0 )
			, vsInUsedMask( 0 )
			, bUsesAddrReg( false )
			, bUsesLoopReg( false )
			, bUsesPosOut( false )
			, bUsesFogOut( false )
			, bUsesPSizeOut( false )
			, bUsesVPos( false )
			, bUsesVFace( false )
			, bUsesPred( false )
			, predMask( 0 )
			, usedConstBoolMask( 0 )
			, usedConstIntMask( 0 )
			, usedSamplerMask( 0 )
			, vsPosOutReg( -1 )
			, vsTexCoordOutMask( 0 )
			, vsColorOutMask( 0 )
			, psColorOutMask( 0 )
			, bWritesDepth( false )
			, maxFloatConstReg( 0 )
			, bUsesAnyFloatConst( false )
			, bHasError( false )
			, localTmpCounter( 0 )
		{
			memset( bDefinedFloat, 0, sizeof( bDefinedFloat ) );
			memset( bDefinedInt, 0, sizeof( bDefinedInt ) );
			memset( defIntVal, 0, sizeof( defIntVal ) );
			memset( bDefinedBool, 0, sizeof( bDefinedBool ) );
			memset( bDefinedBoolVal, 0, sizeof( bDefinedBoolVal ) );
			memset( samplerTypes, 0, sizeof( samplerTypes ) );
			memset( declaredOutputs, 0xFF, sizeof( declaredOutputs ) );
			memset( declaredInputs, 0xFF, sizeof( declaredInputs ) );
			memset( usedVSAttrUsage, 0, sizeof( usedVSAttrUsage ) );
			memset( bHasVSAttr, 0, sizeof( bHasVSAttr ) );
		}

		uint32_t NextToken()
		{
			if ( cur >= endGuard )
			{
				bHasError = true;
				return d3d9tok::SIO_END;
			}
			return *cur++;
		}

		// In SM2+ the address token immediately follows its source operand.
		// Read them together before fetching the next operand (e.g. MAD with
		// c[a0.y + 58] in the first slot of a skinning instruction).
		struct SourceOperand
		{
			uint32_t token;
			uint32_t address;
		};

		SourceOperand NextSource()
		{
			SourceOperand operand = { NextToken(), 0 };
			if ( res.majorVersion >= 2 && ( operand.token & d3d9tok::ADDRMODE_RELATIVE ) )
				operand.address = NextToken();
			return operand;
		}

		void Emit( const char *fmt, ... )
		{
			char buf[2048];
			va_list args;
			va_start( args, fmt );
			vsnprintf( buf, sizeof( buf ), fmt, args );
			va_end( args );

			std::string line;
			for ( int i = 0; i < indent; ++i )
				line += "    ";
			line += buf;
			bodyLines.push_back( line );
		}

		void Fail( const char *fmt, ... )
		{
			if ( !bHasError )
			{
				char buf[512];
				va_list args;
				va_start( args, fmt );
				vsnprintf( buf, sizeof( buf ), fmt, args );
				va_end( args );
				res.errorMessage = buf;
				bHasError = true;
			}
		}

		std::string FormatBoolReg( uint32_t regNum )
		{
			if ( regNum < 16 && bDefinedBool[regNum] )
			{
				return bDefinedBoolVal[regNum] ? "true" : "false";
			}
			usedConstBoolMask |= ( 1u << ( regNum & 15u ) );
			char buf[64];
			snprintf( buf, sizeof( buf ), "(%s.b[%u] != 0)", res.bIsVertexShader ? "vsExtra" : "psExtra", regNum & 15u );
			return buf;
		}

		std::string FormatIntReg( uint32_t regNum, bool scalarX )
		{
			if ( regNum < 16 && bDefinedInt[regNum] )
			{
				char buf[128];
				if ( scalarX )
				{
					snprintf( buf, sizeof( buf ), "%d", defIntVal[regNum][0] );
				}
				else
				{
					snprintf( buf, sizeof( buf ), "int4(%d, %d, %d, %d)",
						defIntVal[regNum][0], defIntVal[regNum][1], defIntVal[regNum][2], defIntVal[regNum][3] );
				}
				return buf;
			}
			usedConstIntMask |= ( 1u << ( regNum & 15u ) );
			char buf[64];
			snprintf( buf, sizeof( buf ), "%s.i[%u]%s", res.bIsVertexShader ? "vsExtra" : "psExtra", regNum & 15u, scalarX ? ".x" : "" );
			return buf;
		}

		std::string RegBaseName( uint32_t tok, bool isDest, bool &bIsScalarOut, bool &bIsIntReg, uint32_t relTok = 0 )
		{
			bIsScalarOut = false;
			bIsIntReg = false;
			uint32_t rt = d3d9tok::GetRegType( tok );
			uint32_t rn = d3d9tok::GetRegNum( tok );
			char buf[128];

			switch ( rt )
			{
				case d3d9tok::SPR_TEMP:
					if ( rn < 32 ) tempMask |= ( 1u << rn );
					snprintf( buf, sizeof( buf ), "r%u", rn );
					return buf;

				case d3d9tok::SPR_INPUT:
					if ( res.bIsVertexShader )
					{
						if ( rn < 16 ) vsInUsedMask |= ( 1u << rn );
						snprintf( buf, sizeof( buf ), "in.v%u", rn );
						return buf;
					}
					else
					{
						if ( res.majorVersion >= 3 )
						{
							snprintf( buf, sizeof( buf ), "psInV%u", rn );
							return buf;
						}
						else
						{
							if ( rn < 2 ) res.varyingColorMask |= ( 1u << rn );
							snprintf( buf, sizeof( buf ), "in.oD%u", rn );
							return buf;
						}
					}

				case d3d9tok::SPR_CONST:
				{
					if ( tok & d3d9tok::ADDRMODE_RELATIVE )
					{
						std::string idxExpr;
						if ( res.majorVersion >= 2 )
						{
							uint32_t relRT = d3d9tok::GetRegType( relTok );
							uint32_t relSwiz = ( relTok & d3d9tok::SWIZZLE_MASK ) >> d3d9tok::SWIZZLE_SHIFT;
							char comp = kXYZW[relSwiz & 3u];
							if ( relRT == d3d9tok::SPR_LOOP )
							{
								bUsesLoopReg = true;
								idxExpr = "aL";
							}
							else
							{
								bUsesAddrReg = true;
								char tmp[32];
								snprintf( tmp, sizeof( tmp ), "int(a0.%c)", comp );
								idxExpr = tmp;
							}
						}
						else
						{
							// SM 1.x implicit relative addressing uses a0.x with no trailing token
							bUsesAddrReg = true;
							idxExpr = "int(a0.x)";
						}
						bUsesAnyFloatConst = true;
						maxFloatConstReg = 255;
						snprintf( buf, sizeof( buf ), "%s[clamp(%s + %u, 0, 255)]",
							res.bIsVertexShader ? "vc" : "pc", idxExpr.c_str(), rn );
						return buf;
					}
					if ( rn < 256 && bDefinedFloat[rn] )
					{
						snprintf( buf, sizeof( buf ), "%sd%u", res.bIsVertexShader ? "vd" : "pd", rn );
						return buf;
					}
					bUsesAnyFloatConst = true;
					if ( rn > maxFloatConstReg && rn < 256 )
						maxFloatConstReg = rn;
					snprintf( buf, sizeof( buf ), "%s[%u]", res.bIsVertexShader ? "vc" : "pc", std::min( rn, 255u ) );
					return buf;
				}

				case d3d9tok::SPR_ADDR:
					if ( res.bIsVertexShader )
					{
						bUsesAddrReg = true;
						return "a0";
					}
					else
					{
						if ( rn < 16 ) res.varyingTexCoordMask |= ( 1u << rn );
						snprintf( buf, sizeof( buf ), "in.oT%u", rn );
						return buf;
					}

				case d3d9tok::SPR_RASTOUT:
					if ( rn == 0 )
					{
						bUsesPosOut = true;
						return "vTempPos";
					}
					else if ( rn == 1 )
					{
						bUsesFogOut = true;
						bIsScalarOut = true;
						return "vTempFog";
					}
					else
					{
						bUsesPSizeOut = true;
						bIsScalarOut = true;
						return "vTempPSize";
					}

				case d3d9tok::SPR_ATTROUT:
					if ( rn < 2 ) vsColorOutMask |= ( 1u << rn );
					snprintf( buf, sizeof( buf ), "out.oD%u", rn );
					return buf;

				case d3d9tok::SPR_TEXCRDOUT:
					if ( res.bIsVertexShader )
					{
						if ( res.majorVersion >= 3 )
						{
							if ( (int32_t)rn == vsPosOutReg )
							{
								bUsesPosOut = true;
								return "vTempPos";
							}
							snprintf( buf, sizeof( buf ), "vsOutO%u", rn );
							return buf;
						}
						else
						{
							if ( rn < 16 ) vsTexCoordOutMask |= ( 1u << rn );
							snprintf( buf, sizeof( buf ), "out.oT%u", rn );
							return buf;
						}
					}
					else
					{
						if ( rn < 4 ) psColorOutMask |= ( 1u << rn );
						snprintf( buf, sizeof( buf ), "oC%u", std::min( rn, 3u ) );
						return buf;
					}

				case d3d9tok::SPR_COLOROUT:
					if ( rn < 4 ) psColorOutMask |= ( 1u << rn );
					snprintf( buf, sizeof( buf ), "oC%u", std::min( rn, 3u ) );
					return buf;

				case d3d9tok::SPR_DEPTHOUT:
					bWritesDepth = true;
					bIsScalarOut = true;
					return "oDepthVal";

				case d3d9tok::SPR_CONSTINT:
					bIsIntReg = true;
					return FormatIntReg( rn, false );

				case d3d9tok::SPR_CONSTBOOL:
					bIsIntReg = true;
					bIsScalarOut = true;
					return FormatBoolReg( rn );

				case d3d9tok::SPR_LOOP:
					bIsIntReg = true;
					bIsScalarOut = true;
					bUsesLoopReg = true;
					return "aL";

				case d3d9tok::SPR_MISCTYPE:
					if ( rn == 0 )
					{
						bUsesVPos = true;
						return "float4(in.position.x, in.position.y, in.position.z, 1.0f)";
					}
					else
					{
						bUsesVFace = true;
						bIsScalarOut = true;
						return "(in.frontFacing ? 1.0f : -1.0f)";
					}

				case d3d9tok::SPR_PREDICATE:
					bUsesPred = true;
					if ( rn < 4 ) predMask |= ( 1u << rn );
					snprintf( buf, sizeof( buf ), "p%u", rn );
					return buf;

				case d3d9tok::SPR_SAMPLER:
					snprintf( buf, sizeof( buf ), "s%u", rn );
					return buf;

				default:
					Fail( "Unsupported register type %u (reg %u)", rt, rn );
					return "float4(0.0f)";
			}
		}

		static std::string DecodeSwizzleChars( uint32_t tok, int wantedCount, bool isScalarBase )
		{
			if ( isScalarBase )
				return "";
			uint32_t sw = ( tok & d3d9tok::SWIZZLE_MASK ) >> d3d9tok::SWIZZLE_SHIFT;
			uint32_t idx[4] = {
				( sw >> 0 ) & 3u,
				( sw >> 2 ) & 3u,
				( sw >> 4 ) & 3u,
				( sw >> 6 ) & 3u,
			};
			// Replicate if all 4 equal and wanted == 1 or wanted == 4
			if ( wantedCount <= 0 )
			{
				if ( idx[0] == idx[1] && idx[1] == idx[2] && idx[2] == idx[3] )
				{
					std::string r = ".";
					r += kXYZW[idx[0]];
					return r;
				}
				if ( sw == 0xE4u )
					return "";
				wantedCount = 4;
			}
			std::string r = ".";
			for ( int i = 0; i < wantedCount; ++i )
			{
				r += kXYZW[idx[i]];
			}
			return r;
		}

		// Extracts exact component slice from a source token matching a destination write mask count.
		// Handles D3D9 write-mask-aligned component selection:
		// e.g., `mul r0.yz, r1, r2.w` -> src0 = r1.yz, src1 = r2.ww!
		std::string FormatSrc( SourceOperand operand, int dstMaskBits, int forceCount = 0 )
		{
			const uint32_t tok = operand.token;
			bool bScalar = false, bIsInt = false;
			std::string base = RegBaseName( tok, false, bScalar, bIsInt, operand.address );

			uint32_t sw = ( tok & d3d9tok::SWIZZLE_MASK ) >> d3d9tok::SWIZZLE_SHIFT;
			uint32_t idx[4] = {
				( sw >> 0 ) & 3u,
				( sw >> 2 ) & 3u,
				( sw >> 4 ) & 3u,
				( sw >> 6 ) & 3u,
			};

			std::string expr = base;
			if ( !bScalar )
			{
				if ( forceCount > 0 )
				{
					if ( !( forceCount == 4 && sw == 0xE4u ) )
					{
						expr += '.';
						for ( int i = 0; i < forceCount; ++i )
							expr += kXYZW[idx[i]];
					}
				}
				else
				{
					// Select components corresponding to enabled bits in dstMaskBits (D3D9 rule!)
					int m = dstMaskBits & 0x0F;
					if ( m == 0 ) m = 0x0F;
					if ( m != 0x0F || sw != 0xE4u )
					{
						// Check if all selected bits map to same swizzle component
						int selCount = 0;
						uint32_t first = 0;
						bool allSame = true;
						std::string swStr;
						for ( int b = 0; b < 4; ++b )
						{
							if ( m & ( 1 << b ) )
							{
								if ( selCount == 0 ) first = idx[b];
								else if ( idx[b] != first ) allSame = false;
								swStr += kXYZW[idx[b]];
								++selCount;
							}
						}
						if ( selCount == 1 || allSame )
						{
							expr += '.';
							expr += kXYZW[first];
						}
						else if ( !( selCount == 4 && sw == 0xE4u ) )
						{
							expr += '.';
							expr += swStr;
						}
					}
				}
			}

			// Apply D3D9 source modifier
			uint32_t mod = tok & d3d9tok::SRCMOD_MASK;
			switch ( mod )
			{
				case d3d9tok::SRCMOD_NONE:    break;
				case d3d9tok::SRCMOD_NEG:     expr = "(-(" + expr + "))"; break;
				case d3d9tok::SRCMOD_ABS:     expr = "abs(" + expr + ")"; break;
				case d3d9tok::SRCMOD_ABSNEG:  expr = "(-abs(" + expr + "))"; break;
				case d3d9tok::SRCMOD_BIAS:    expr = "((" + expr + ") - 0.5f)"; break;
				case d3d9tok::SRCMOD_BIASNEG: expr = "(-( (" + expr + ") - 0.5f ))"; break;
				case d3d9tok::SRCMOD_SIGN:    expr = "((" + expr + ") * 2.0f - 1.0f)"; break;
				case d3d9tok::SRCMOD_SIGNNEG: expr = "(-( (" + expr + ") * 2.0f - 1.0f ))"; break;
				case d3d9tok::SRCMOD_COMP:    expr = "(1.0f - (" + expr + "))"; break;
				case d3d9tok::SRCMOD_X2:      expr = "((" + expr + ") * 2.0f)"; break;
				case d3d9tok::SRCMOD_X2NEG:   expr = "(-((" + expr + ") * 2.0f))"; break;
				case d3d9tok::SRCMOD_NOT:     expr = "(!(" + expr + "))"; break;
				default: break;
			}
			return expr;
		}

		// Extracts a single lane `lane` (0..3) of a source register token with modifiers.
		std::string FormatSrcLane( SourceOperand tok, int lane )
		{
			return FormatSrc( tok, 1 << ( lane & 3 ), 0 );
		}

		std::string FormatDst( uint32_t tok, int &maskBitsOut, int &maskCountOut )
		{
			bool bScalar = false, bIsInt = false;
			std::string base = RegBaseName( tok, true, bScalar, bIsInt );
			uint32_t m = tok & d3d9tok::WRITEMASK_ALL;
			if ( bScalar )
			{
				maskBitsOut = 0x1;
				maskCountOut = 1;
				return base;
			}
			if ( m == 0 || m == d3d9tok::WRITEMASK_ALL )
			{
				maskBitsOut = 0x0F;
				maskCountOut = 4;
				return base;
			}
			maskBitsOut = (int)( ( m >> 16 ) & 0x0F );
			maskCountOut = MaskCount( tok );
			return base + MaskString( tok );
		}

		void EmitAssign( uint32_t dstTok, const std::string &rhs )
		{
			int maskBits = 0x0F, maskCount = 4;
			std::string dst = FormatDst( dstTok, maskBits, maskCount );
			if ( dstTok & d3d9tok::DSTMOD_SATURATE )
			{
				Emit( "%s = saturate(%s);", dst.c_str(), rhs.c_str() );
			}
			else
			{
				Emit( "%s = %s;", dst.c_str(), rhs.c_str() );
			}
		}

		void HandleDCL()
		{
			uint32_t usageTok = NextToken();
			uint32_t regTok = NextToken();
			uint32_t rt = d3d9tok::GetRegType( regTok );
			uint32_t rn = d3d9tok::GetRegNum( regTok );
			uint32_t usage = usageTok & d3d9tok::DCL_USAGE_MASK;
			uint32_t usageIdx = ( usageTok & d3d9tok::DCL_USAGEINDEX_MASK ) >> d3d9tok::DCL_USAGEINDEX_SHIFT;

			if ( res.bIsVertexShader )
			{
				if ( res.majorVersion >= 3 && rt == d3d9tok::SPR_TEXCRDOUT )
				{
					if ( rn < 32 )
						declaredOutputs[rn] = usageTok;
					if ( usage == d3d9tok::USAGE_POSITION )
					{
						vsPosOutReg = (int32_t)rn;
						bUsesPosOut = true;
					}
					else if ( usage == d3d9tok::USAGE_TEXCOORD && usageIdx < 16 )
					{
						vsTexCoordOutMask |= ( 1u << usageIdx );
					}
					else if ( usage == d3d9tok::USAGE_COLOR && usageIdx < 2 )
					{
						vsColorOutMask |= ( 1u << usageIdx );
					}
					else if ( usage == d3d9tok::USAGE_FOG )
					{
						bUsesFogOut = true;
					}
					else if ( usage == d3d9tok::USAGE_PSIZE )
					{
						bUsesPSizeOut = true;
					}
				}
				else if ( rt == d3d9tok::SPR_INPUT )
				{
					if ( rn < 16 )
					{
						vsInUsedMask |= ( 1u << rn );
						bHasVSAttr[rn] = true;
						usedVSAttrUsage[rn] = ( usage << 4 ) | usageIdx;
						res.vtxAttribMap[rn] = (uint8_t)( ( usage << 4 ) | usageIdx );
					}
				}
				else if ( rt == d3d9tok::SPR_SAMPLER )
				{
					if ( rn < 16 )
					{
						uint32_t tt = usageTok & d3d9tok::TEXTURETYPE_MASK;
						if ( tt == d3d9tok::STT_CUBE ) samplerTypes[rn] = kMetalSamplerCube;
						else if ( tt == d3d9tok::STT_VOLUME ) samplerTypes[rn] = kMetalSampler3D;
						else samplerTypes[rn] = kMetalSampler2D;
						usedSamplerMask |= ( 1u << rn );
					}
				}
			}
			else // Pixel shader
			{
				if ( rt == d3d9tok::SPR_SAMPLER )
				{
					if ( rn < 16 )
					{
						uint32_t tt = usageTok & d3d9tok::TEXTURETYPE_MASK;
						if ( tt == d3d9tok::STT_CUBE ) samplerTypes[rn] = kMetalSamplerCube;
						else if ( tt == d3d9tok::STT_VOLUME ) samplerTypes[rn] = kMetalSampler3D;
						else samplerTypes[rn] = kMetalSampler2D;
						usedSamplerMask |= ( 1u << rn );
					}
				}
				else if ( res.majorVersion >= 3 && rt == d3d9tok::SPR_INPUT )
				{
					if ( rn < 32 )
						declaredInputs[rn] = usageTok;
					if ( usage == d3d9tok::USAGE_TEXCOORD && usageIdx < 16 )
					{
						res.varyingTexCoordMask |= ( 1u << usageIdx );
					}
					else if ( usage == d3d9tok::USAGE_COLOR && usageIdx < 2 )
					{
						res.varyingColorMask |= ( 1u << usageIdx );
					}
				}
				else if ( rt == d3d9tok::SPR_ADDR ) // SPR_TEXTURE in PS 2.0
				{
					if ( rn < 16 )
						res.varyingTexCoordMask |= ( 1u << rn );
				}
				else if ( rt == d3d9tok::SPR_MISCTYPE )
				{
					if ( rn == 0 ) bUsesVPos = true;
					else bUsesVFace = true;
				}
			}
		}

		void HandleDEF()
		{
			uint32_t dstTok = NextToken();
			uint32_t rn = d3d9tok::GetRegNum( dstTok );
			float vals[4];
			for ( int i = 0; i < 4; ++i )
				vals[i] = d3d9tok::BitsToFloat( NextToken() );

			if ( rn < 256 )
			{
				bDefinedFloat[rn] = true;
				char buf[512];
				snprintf( buf, sizeof( buf ), "constexpr float4 %sd%u = float4(%s, %s, %s, %s);",
					res.bIsVertexShader ? "vd" : "pd", rn,
					FmtFloat( vals[0] ).c_str(),
					FmtFloat( vals[1] ).c_str(),
					FmtFloat( vals[2] ).c_str(),
					FmtFloat( vals[3] ).c_str() );
				constDefs.push_back( buf );
			}
		}

		void HandleDEFI()
		{
			uint32_t dstTok = NextToken();
			uint32_t rn = d3d9tok::GetRegNum( dstTok );
			int32_t vals[4];
			for ( int i = 0; i < 4; ++i )
				vals[i] = (int32_t)NextToken();
			if ( rn < 16 )
			{
				bDefinedInt[rn] = true;
				memcpy( defIntVal[rn], vals, sizeof( vals ) );
			}
		}

		void HandleDEFB()
		{
			uint32_t dstTok = NextToken();
			uint32_t rn = d3d9tok::GetRegNum( dstTok );
			uint32_t val = NextToken();
			if ( rn < 16 )
			{
				bDefinedBool[rn] = true;
				bDefinedBoolVal[rn] = ( val != 0 );
			}
		}

		void HandleMatrixMul( uint32_t op )
		{
			int rows = 4, cols = 4;
			switch ( op )
			{
				case d3d9tok::SIO_M4x4: rows = 4; cols = 4; break;
				case d3d9tok::SIO_M4x3: rows = 3; cols = 4; break;
				case d3d9tok::SIO_M3x4: rows = 4; cols = 3; break;
				case d3d9tok::SIO_M3x3: rows = 3; cols = 3; break;
				case d3d9tok::SIO_M3x2: rows = 2; cols = 3; break;
				default: break;
			}
			uint32_t dstTok = NextToken();
			SourceOperand src0Tok = NextSource();
			SourceOperand src1Tok = NextSource();

			std::string v = FormatSrc( src0Tok, 0x0F, cols );
			// Evaluate all rows into a temp first so dst can alias src0!
			uint32_t tid = localTmpCounter++;
			std::string tmpName = "m_tmp" + std::to_string( tid );
			Emit( "float4 %s = float4(0.0f);", tmpName.c_str() );

			uint32_t baseReg = d3d9tok::GetRegNum( src1Tok.token );
			for ( int r = 0; r < rows; ++r )
			{
				SourceOperand rowTok = src1Tok;
				rowTok.token = ( src1Tok.token & ~d3d9tok::REGNUM_MASK ) | ( ( baseReg + r ) & d3d9tok::REGNUM_MASK );
				std::string rowVec = FormatSrc( rowTok, 0x0F, cols );
				Emit( "%s.%c = dot(%s, %s);", tmpName.c_str(), kXYZW[r], v.c_str(), rowVec.c_str() );
			}
			int mb = 0, mc = 4;
			std::string dst = FormatDst( dstTok, mb, mc );
			std::string rhs = tmpName + MaskString( dstTok );
			if ( dstTok & d3d9tok::DSTMOD_SATURATE )
				Emit( "%s = saturate(%s);", dst.c_str(), rhs.c_str() );
			else
				Emit( "%s = %s;", dst.c_str(), rhs.c_str() );
		}

		void HandleTEX( uint32_t opTok, uint32_t op )
		{
			uint32_t dstTok = NextToken();
			SourceOperand coordTok = NextSource();
			uint32_t sampTok = NextToken();

			uint32_t sampNum = d3d9tok::GetRegNum( sampTok ) & 15u;
			usedSamplerMask |= ( 1u << sampNum );
			uint32_t st = samplerTypes[sampNum];
			if ( st == kMetalSamplerUnused )
			{
				st = kMetalSampler2D;
				samplerTypes[sampNum] = st;
			}

			char texName[16], smpName[16];
			snprintf( texName, sizeof( texName ), "tex%u", sampNum );
			snprintf( smpName, sizeof( smpName ), "smp%u", sampNum );

			const bool isShadow = !res.bIsVertexShader && ( st == kMetalSampler2D ) && ( ( opts.shadowDepthSamplerMask & ( 1 << sampNum ) ) != 0 );
			const uint32_t spec = ( opTok & d3d9tok::SPECIFIC_MASK ) >> d3d9tok::SPECIFIC_SHIFT;

			std::string sampleExpr;
			if ( op == d3d9tok::SIO_TEXLDL )
			{
				std::string c = FormatSrc( coordTok, 0x0F, 4 );
				if ( st == kMetalSamplerCube )
				{
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", (" + c + ").xyz, level((" + c + ").w))";
				}
				else if ( st == kMetalSampler3D )
				{
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", (" + c + ").xyz, level((" + c + ").w))";
				}
				else if ( isShadow )
				{
					sampleExpr = "float4(" + std::string( texName ) + ".sample_compare(" + smpName + ", (" + c + ").xy, (" + c + ").z, level(0.0f)))";
				}
				else
				{
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", (" + c + ").xy, level((" + c + ").w))";
				}
			}
			else if ( isShadow )
			{
				std::string c = FormatSrc( coordTok, 0x0F, 3 );
				sampleExpr = "float4(" + std::string( texName ) + ".sample_compare(" + smpName + ", (" + c + ").xy, (" + c + ").z))";
			}
			else if ( st == kMetalSamplerCube )
			{
				std::string c = FormatSrc( coordTok, 0x0F, 3 );
				if ( spec == d3d9tok::TEXLD_BIAS )
				{
					std::string c4 = FormatSrc( coordTok, 0x0F, 4 );
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", (" + c4 + ").xyz, bias((" + c4 + ").w))";
				}
				else
				{
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", " + c + ")";
				}
			}
			else if ( st == kMetalSampler3D )
			{
				std::string c = FormatSrc( coordTok, 0x0F, 3 );
				if ( spec == d3d9tok::TEXLD_BIAS )
				{
					std::string c4 = FormatSrc( coordTok, 0x0F, 4 );
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", (" + c4 + ").xyz, bias((" + c4 + ").w))";
				}
				else
				{
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", " + c + ")";
				}
			}
			else // 2D
			{
				if ( spec == d3d9tok::TEXLD_PROJECT )
				{
					std::string c4 = FormatSrc( coordTok, 0x0F, 4 );
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", (" + c4 + ").xy / (" + c4 + ").w)";
				}
				else if ( spec == d3d9tok::TEXLD_BIAS )
				{
					std::string c4 = FormatSrc( coordTok, 0x0F, 4 );
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", (" + c4 + ").xy, bias((" + c4 + ").w))";
				}
				else
				{
					std::string c2 = FormatSrc( coordTok, 0x0F, 2 );
					sampleExpr = std::string( texName ) + ".sample(" + smpName + ", " + c2 + ")";
				}
			}

			int mb = 0, mc = 4;
			std::string dst = FormatDst( dstTok, mb, mc );
			if ( mc != 4 )
			{
				std::string sw = MaskString( dstTok );
				sampleExpr = "(" + sampleExpr + ")" + sw;
			}
			if ( dstTok & d3d9tok::DSTMOD_SATURATE )
				Emit( "%s = saturate(%s);", dst.c_str(), sampleExpr.c_str() );
			else
				Emit( "%s = %s;", dst.c_str(), sampleExpr.c_str() );
		}

		void HandleTEXLDD()
		{
			uint32_t dstTok = NextToken();
			SourceOperand coordTok = NextSource();
			uint32_t sampTok = NextToken();
			SourceOperand ddxTok = NextSource();
			SourceOperand ddyTok = NextSource();

			uint32_t sampNum = d3d9tok::GetRegNum( sampTok ) & 15u;
			usedSamplerMask |= ( 1u << sampNum );
			uint32_t st = samplerTypes[sampNum];
			if ( st == kMetalSamplerUnused )
			{
				st = kMetalSampler2D;
				samplerTypes[sampNum] = st;
			}
			char texName[16], smpName[16];
			snprintf( texName, sizeof( texName ), "tex%u", sampNum );
			snprintf( smpName, sizeof( smpName ), "smp%u", sampNum );

			std::string expr;
			if ( st == kMetalSamplerCube )
			{
				expr = std::string( texName ) + ".sample(" + smpName + ", " + FormatSrc( coordTok, 0x0F, 3 ) +
					", gradientcube(" + FormatSrc( ddxTok, 0x0F, 3 ) + ", " + FormatSrc( ddyTok, 0x0F, 3 ) + "))";
			}
			else if ( st == kMetalSampler3D )
			{
				expr = std::string( texName ) + ".sample(" + smpName + ", " + FormatSrc( coordTok, 0x0F, 3 ) +
					", gradient3d(" + FormatSrc( ddxTok, 0x0F, 3 ) + ", " + FormatSrc( ddyTok, 0x0F, 3 ) + "))";
			}
			else
			{
				expr = std::string( texName ) + ".sample(" + smpName + ", " + FormatSrc( coordTok, 0x0F, 2 ) +
					", gradient2d(" + FormatSrc( ddxTok, 0x0F, 2 ) + ", " + FormatSrc( ddyTok, 0x0F, 2 ) + "))";
			}
			int mb = 0, mc = 4;
			std::string dst = FormatDst( dstTok, mb, mc );
			if ( mc != 4 )
				expr = "(" + expr + ")" + MaskString( dstTok );
			if ( dstTok & d3d9tok::DSTMOD_SATURATE )
				Emit( "%s = saturate(%s);", dst.c_str(), expr.c_str() );
			else
				Emit( "%s = %s;", dst.c_str(), expr.c_str() );
		}

		bool Run( const uint32_t *pFunc )
		{
			cur = pFunc;
			uint32_t verTok = NextToken();
			if ( ( verTok & 0xFFFF0000u ) == 0xFFFF0000u )
			{
				res.bIsVertexShader = false;
			}
			else if ( ( verTok & 0xFFFF0000u ) == 0xFFFE0000u )
			{
				res.bIsVertexShader = true;
			}
			else
			{
				Fail( "Invalid D3D9 shader version token: 0x%08x", verTok );
				return false;
			}

			res.majorVersion = d3d9tok::GetMajor( verTok );
			res.minorVersion = d3d9tok::GetMinor( verTok );

			while ( !bHasError )
			{
				uint32_t opTok = NextToken();
				uint32_t op = opTok & d3d9tok::OPCODE_MASK;
				if ( op == d3d9tok::SIO_END )
					break;

				switch ( op )
				{
					case d3d9tok::SIO_NOP:
					case d3d9tok::SIO_PHASE:
						break;

					case d3d9tok::SIO_COMMENT:
					{
						uint32_t nSkip = ( opTok & d3d9tok::COMMENT_SIZE_MASK ) >> d3d9tok::COMMENT_SIZE_SHIFT;
						cur += nSkip;
						break;
					}

					case d3d9tok::SIO_DCL:
						HandleDCL();
						break;

					case d3d9tok::SIO_DEF:
						HandleDEF();
						break;

					case d3d9tok::SIO_DEFI:
						HandleDEFI();
						break;

					case d3d9tok::SIO_DEFB:
						HandleDEFB();
						break;

					case d3d9tok::SIO_MOV:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						if ( dst & d3d9tok::DSTMOD_SATURATE )
							Emit( "%s = saturate(%s);", dStr.c_str(), sStr.c_str() );
						else
							Emit( "%s = %s;", dStr.c_str(), sStr.c_str() );
						break;
					}

					case d3d9tok::SIO_MOVA:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						// D3D9 MOVA rounds to nearest integer (ties away from zero or rint)
						Emit( "%s = rint(%s);", dStr.c_str(), sStr.c_str() );
						break;
					}

					case d3d9tok::SIO_RCP:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						std::string expr = "(1.0f / (" + sStr + "))";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_RSQ:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						std::string expr = "rsqrt(abs(" + sStr + "))";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_EXP:
					case d3d9tok::SIO_EXPP:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						std::string expr = "exp2(" + sStr + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_LOG:
					case d3d9tok::SIO_LOGP:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						std::string expr = "log2(abs(" + sStr + "))";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_FRC:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						std::string expr = "fract(" + sStr + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_ABS:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						std::string expr = "abs(" + sStr + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_NRM:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string s3 = FormatSrc( s0, 0x0F, 3 );
						// Normalize xyz; preserve w safe behavior if dst writes w
						if ( mc == 3 && mb == 0x07 )
						{
							Emit( "%s = normalize(%s);", dStr.c_str(), s3.c_str() );
						}
						else
						{
							uint32_t tid = localTmpCounter++;
							Emit( "float3 n_tmp%u = normalize(%s);", tid, s3.c_str() );
							std::string sw = MaskString( dst );
							if ( sw.empty() )
							{
								Emit( "%s = float4(n_tmp%u, 0.0f);", dStr.c_str(), tid );
							}
							else
							{
								Emit( "%s = float4(n_tmp%u, 0.0f)%s;", dStr.c_str(), tid, sw.c_str() );
							}
						}
						break;
					}

					case d3d9tok::SIO_DSX:
					case d3d9tok::SIO_DSY:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						const char *fn = ( op == d3d9tok::SIO_DSX ) ? "dfdx" : "dfdy";
						Emit( "%s = %s(%s);", dStr.c_str(), fn, sStr.c_str() );
						break;
					}

					case d3d9tok::SIO_SGN:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						// SM2/SM3 sgn takes 2 dummy temp registers
						NextToken();
						NextToken();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string sStr = FormatSrc( s0, mb );
						Emit( "%s = sign(%s);", dStr.c_str(), sStr.c_str() );
						break;
					}

					case d3d9tok::SIO_LIT:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string s4 = FormatSrc( s0, 0x0F, 4 );
						uint32_t tid = localTmpCounter++;
						Emit( "float4 lit_s%u = %s;", tid, s4.c_str() );
						Emit( "float4 lit_r%u = float4(1.0f, max(lit_s%u.x, 0.0f), (lit_s%u.x > 0.0f && lit_s%u.y > 0.0f) ? pow(lit_s%u.y, clamp(lit_s%u.w, -127.996f, 127.996f)) : 0.0f, 1.0f);",
							tid, tid, tid, tid, tid, tid );
						Emit( "%s = lit_r%u%s;", dStr.c_str(), tid, MaskString( dst ).c_str() );
						break;
					}

					case d3d9tok::SIO_DST:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, 0x0F, 4 );
						std::string b = FormatSrc( s1, 0x0F, 4 );
						std::string expr = "float4(1.0f, (" + a + ").y * (" + b + ").y, (" + a + ").z, (" + b + ").w)" + MaskString( dst );
						Emit( "%s = %s;", dStr.c_str(), expr.c_str() );
						break;
					}

					case d3d9tok::SIO_ADD:
					case d3d9tok::SIO_SUB:
					case d3d9tok::SIO_MUL:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, mb );
						std::string b = FormatSrc( s1, mb );
						const char *oper = ( op == d3d9tok::SIO_ADD ) ? "+" : ( op == d3d9tok::SIO_SUB ? "-" : "*" );
						std::string expr = "(" + a + " " + oper + " " + b + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_MIN:
					case d3d9tok::SIO_MAX:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, mb );
						std::string b = FormatSrc( s1, mb );
						const char *fn = ( op == d3d9tok::SIO_MIN ) ? "min" : "max";
						std::string expr = std::string( fn ) + "(" + a + ", " + b + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_POW:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, mb );
						std::string b = FormatSrc( s1, mb );
						// Safe pow matching D3D9 (abs base avoids NaN on -1e-6 FP noise)
						std::string expr = "pow(abs(" + a + "), " + b + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_SLT:
					case d3d9tok::SIO_SGE:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, mb );
						std::string b = FormatSrc( s1, mb );
						const char *cmpOp = ( op == d3d9tok::SIO_SLT ) ? "<" : ">=";
						std::string expr = FloatType( mc ) + "((" + a + ") " + cmpOp + " (" + b + "))";
						Emit( "%s = %s;", dStr.c_str(), expr.c_str() );
						break;
					}

					case d3d9tok::SIO_DP3:
					case d3d9tok::SIO_DP4:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						int n = ( op == d3d9tok::SIO_DP3 ) ? 3 : 4;
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, 0x0F, n );
						std::string b = FormatSrc( s1, 0x0F, n );
						std::string expr = "dot(" + a + ", " + b + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_CRS:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, 0x0F, 3 );
						std::string b = FormatSrc( s1, 0x0F, 3 );
						std::string expr = "cross(" + a + ", " + b + ")";
						if ( mc != 3 )
							expr = "float4(" + expr + ", 0.0f)" + MaskString( dst );
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_MAD:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						SourceOperand s2 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, mb );
						std::string b = FormatSrc( s1, mb );
						std::string c = FormatSrc( s2, mb );
						std::string expr = "fma(" + a + ", " + b + ", " + c + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_LRP:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						SourceOperand s2 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string t = FormatSrc( s0, mb );
						std::string x = FormatSrc( s1, mb );
						std::string y = FormatSrc( s2, mb );
						// D3D9 LRP: dst = src0 * src1 + (1 - src0) * src2 = mix(src2, src1, src0)
						std::string expr = "mix(" + y + ", " + x + ", " + t + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_DP2ADD:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						SourceOperand s2 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string a = FormatSrc( s0, 0x0F, 2 );
						std::string b = FormatSrc( s1, 0x0F, 2 );
						std::string c = FormatSrc( s2, 0x01, 1 );
						std::string expr = "(dot(" + a + ", " + b + ") + " + c + ")";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_CMP:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						SourceOperand s2 = NextSource();
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string c0 = FormatSrc( s0, mb );
						std::string c1 = FormatSrc( s1, mb );
						std::string c2 = FormatSrc( s2, mb );
						// Metal select(falseVal, trueVal, cond) evaluates component-wise atomically!
						std::string expr = "select(" + FloatType( mc ) + "(" + c2 + "), " + FloatType( mc ) + "(" + c1 + "), " + FloatType( mc ) + "(" + c0 + ") >= 0.0f)";
						Emit( "%s = %s;", dStr.c_str(), ( dst & d3d9tok::DSTMOD_SATURATE ) ? ( "saturate(" + expr + ")" ).c_str() : expr.c_str() );
						break;
					}

					case d3d9tok::SIO_SINCOS:
					{
						uint32_t dst = NextToken();
						SourceOperand s0 = NextSource();
						if ( res.majorVersion < 3 )
						{
							NextToken(); // Taylor const 1
							NextToken(); // Taylor const 2
						}
						int mb = 0, mc = 4;
						std::string dStr = FormatDst( dst, mb, mc );
						std::string angle = FormatSrc( s0, 0x01, 1 );
						uint32_t tid = localTmpCounter++;
						Emit( "float sc_c%u = 0.0f; float sc_s%u = sincos(%s, sc_c%u);", tid, tid, angle.c_str(), tid );
						// D3D9 SINCOS: dst.x = cos(angle), dst.y = sin(angle)
						if ( mb == 0x01 )
							Emit( "%s = sc_c%u;", dStr.c_str(), tid );
						else if ( mb == 0x02 )
							Emit( "%s = sc_s%u;", dStr.c_str(), tid );
						else
							Emit( "%s = float2(sc_c%u, sc_s%u);", dStr.c_str(), tid, tid );
						break;
					}

					case d3d9tok::SIO_M4x4:
					case d3d9tok::SIO_M4x3:
					case d3d9tok::SIO_M3x4:
					case d3d9tok::SIO_M3x3:
					case d3d9tok::SIO_M3x2:
						HandleMatrixMul( op );
						break;

					case d3d9tok::SIO_TEX:
					case d3d9tok::SIO_TEXLDL:
						HandleTEX( opTok, op );
						break;

					case d3d9tok::SIO_TEXLDD:
						HandleTEXLDD();
						break;

					case d3d9tok::SIO_TEXKILL:
					{
						SourceOperand src = NextSource();
						std::string v = FormatSrc( src, 0x0F, 3 );
						Emit( "if (any((%s) < 0.0f)) discard_fragment();", v.c_str() );
						break;
					}

					case d3d9tok::SIO_IF:
					{
						SourceOperand src = NextSource();
						uint32_t rt = d3d9tok::GetRegType( src.token );
						std::string cond;
						if ( rt == d3d9tok::SPR_CONSTBOOL )
						{
							cond = FormatBoolReg( d3d9tok::GetRegNum( src.token ) );
							if ( ( src.token & d3d9tok::SRCMOD_MASK ) == d3d9tok::SRCMOD_NOT )
								cond = "!(" + cond + ")";
						}
						else
						{
							cond = "(" + FormatSrc( src, 0x01, 1 ) + " != 0.0f)";
						}
						Emit( "if (%s) {", cond.c_str() );
						++indent;
						break;
					}

					case d3d9tok::SIO_IFC:
					{
						uint32_t cmp = ( opTok & d3d9tok::COMPARISON_MASK ) >> d3d9tok::COMPARISON_SHIFT;
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						std::string a = FormatSrc( s0, 0x01, 1 );
						std::string b = FormatSrc( s1, 0x01, 1 );
						Emit( "if (%s %s %s) {", a.c_str(), CompareOpStr( cmp ), b.c_str() );
						++indent;
						break;
					}

					case d3d9tok::SIO_ELSE:
						if ( indent > 1 ) --indent;
						Emit( "} else {" );
						++indent;
						break;

					case d3d9tok::SIO_ENDIF:
						if ( indent > 1 ) --indent;
						Emit( "}" );
						break;

					case d3d9tok::SIO_REP:
					{
						SourceOperand s0 = NextSource();
						std::string countExpr = FormatIntReg( d3d9tok::GetRegNum( s0.token ), true );
						char lv[32];
						snprintf( lv, sizeof( lv ), "rep_i%d", loopCounter++ );
						Emit( "for (int %s = 0; %s < %s; ++%s) {", lv, lv, countExpr.c_str(), lv );
						loopVarStack.push_back( lv );
						++indent;
						break;
					}

					case d3d9tok::SIO_ENDREP:
						if ( indent > 1 ) --indent;
						Emit( "}" );
						if ( !loopVarStack.empty() ) loopVarStack.pop_back();
						break;

					case d3d9tok::SIO_LOOP:
					{
						NextToken(); // aL
						uint32_t iRegTok = NextToken();
						uint32_t rn = d3d9tok::GetRegNum( iRegTok );
						std::string iVec = FormatIntReg( rn, false );
						bUsesLoopReg = true;
						char lv[32];
						snprintf( lv, sizeof( lv ), "loop_k%d", loopCounter++ );
						Emit( "for (int %s = 0; %s < (%s).x; ++%s) { aL = (%s).y + %s * (%s).z;",
							lv, lv, iVec.c_str(), lv, iVec.c_str(), lv, iVec.c_str() );
						loopVarStack.push_back( lv );
						++indent;
						break;
					}

					case d3d9tok::SIO_ENDLOOP:
						if ( indent > 1 ) --indent;
						Emit( "}" );
						if ( !loopVarStack.empty() ) loopVarStack.pop_back();
						break;

					case d3d9tok::SIO_BREAK:
						Emit( "break;" );
						break;

					case d3d9tok::SIO_BREAKC:
					{
						uint32_t cmp = ( opTok & d3d9tok::COMPARISON_MASK ) >> d3d9tok::COMPARISON_SHIFT;
						SourceOperand s0 = NextSource();
						SourceOperand s1 = NextSource();
						Emit( "if (%s %s %s) break;", FormatSrc( s0, 0x01, 1 ).c_str(), CompareOpStr( cmp ), FormatSrc( s1, 0x01, 1 ).c_str() );
						break;
					}

					case d3d9tok::SIO_RET:
						Emit( "break;" );
						break;

					default:
					{
						// Skip operands cleanly based on instruction length field (SM2/SM3)
						uint32_t instLen = ( opTok & d3d9tok::INSTLENGTH_MASK ) >> d3d9tok::INSTLENGTH_SHIFT;
						if ( instLen > 0 )
						{
							cur += instLen;
						}
						else
						{
							Fail( "Unsupported D3D9 opcode %u (token=0x%08x)", op, opTok );
							return false;
						}
						break;
					}
				}
			}

			// Finalize metadata
			res.maxVertexAttribs = 0;
			for ( uint32_t i = 0; i < 16; ++i )
			{
				if ( bHasVSAttr[i] )
					res.maxVertexAttribs = i + 1;
				res.samplerTypes[i] = samplerTypes[i];
			}
			res.samplerMask = usedSamplerMask;
			res.shadowSamplerMask = res.bIsVertexShader ? 0u : ( (uint32_t)opts.shadowDepthSamplerMask & usedSamplerMask );
			res.highWaterFloat = bUsesAnyFloatConst ? ( maxFloatConstReg + 1 ) : 0;
			res.colorOutputMask = psColorOutMask;
			res.bWritesDepth = bWritesDepth;
			res.bUsesClipPlanes = res.bIsVertexShader && opts.bDoUserClipPlanes;
			res.bUsesAlphaTest = !res.bIsVertexShader && ( !psColorOutMask || ( psColorOutMask & 1u ) );

			if ( res.bIsVertexShader )
			{
				res.varyingTexCoordMask = vsTexCoordOutMask;
				res.varyingColorMask = vsColorOutMask;
			}

			AssembleMSL();
			res.bSuccess = !bHasError;
			return res.bSuccess;
		}

		void AssembleMSL()
		{
			std::ostringstream ss;
			ss << "#include <metal_stdlib>\nusing namespace metal;\n\n";
			if ( opts.debugLabel && opts.debugLabel[0] )
			{
				ss << "// " << opts.debugLabel << "\n";
			}
			ss << "// SM " << res.majorVersion << "." << res.minorVersion
			   << ( res.bIsVertexShader ? " Vertex" : " Pixel" ) << " Shader\n\n";

			if ( res.bIsVertexShader )
			{
				res.entryPointName = "vs_main";
				ss << "struct VSExtra {\n"
				   << "    int4 i[16];\n"
				   << "    int b[16];\n"
				   << "    float4 clipPlanes[2];\n"
				   << "    float4 posFixup;\n"
				   << "    uint clipPlaneMask;\n"
				   << "    uint pad[3];\n"
				   << "};\n\n";

				ss << "struct VSIn {\n";
				for ( uint32_t i = 0; i < 16; ++i )
				{
					if ( vsInUsedMask & ( 1u << i ) )
					{
						ss << "    float4 v" << i << " [[attribute(" << i << ")]];\n";
					}
				}
				ss << "};\n\n";

				ss << "struct VSOut {\n"
				   << "    float4 position [[position]];\n";
				if ( opts.bDoUserClipPlanes )
				{
					ss << "    float clipDist [[clip_distance]] [2];\n";
				}
				for ( uint32_t i = 0; i < 2; ++i )
				{
					if ( vsColorOutMask & ( 1u << i ) )
					{
						ss << "    float4 oD" << i << " [[user(color" << i << ")]];\n";
					}
				}
				for ( uint32_t i = 0; i < 16; ++i )
				{
					if ( vsTexCoordOutMask & ( 1u << i ) )
					{
						bool isCentroid = ( opts.centroidMask & ( 1u << i ) ) != 0;
						ss << "    float4 oT" << i << " [[user(texcoord" << i << ")"
						   << ( isCentroid ? ", centroid_perspective" : "" ) << "]];\n";
					}
				}
				if ( bUsesFogOut )
				{
					ss << "    float fog [[user(fog0)]];\n";
				}
				if ( bUsesPSizeOut )
				{
					ss << "    float pointSize [[point_size]];\n";
				}
				ss << "};\n\n";

				ss << "vertex VSOut vs_main(\n"
				   << "    VSIn in [[stage_in]],\n"
				   << "    constant float4 *vc [[buffer(16)]],\n"
				   << "    constant VSExtra &vsExtra [[buffer(17)]]";
				for ( uint32_t i = 0; i < 16; ++i )
				{
					if ( usedSamplerMask & ( 1u << i ) )
					{
						const char *texType = "texture2d<float>";
						if ( samplerTypes[i] == kMetalSamplerCube ) texType = "texturecube<float>";
						else if ( samplerTypes[i] == kMetalSampler3D ) texType = "texture3d<float>";
						ss << ",\n    " << texType << " tex" << i << " [[texture(" << i << ")]]"
						   << ",\n    sampler smp" << i << " [[sampler(" << i << ")]]";
					}
				}
				ss << ")\n"
				   << "{\n"
				   << "    VSOut out = {};\n"
				   << "    float4 vTempPos = float4(0.0f, 0.0f, 0.0f, 1.0f);\n";
				if ( bUsesFogOut )   ss << "    float vTempFog = 0.0f;\n";
				if ( bUsesPSizeOut ) ss << "    float vTempPSize = 1.0f;\n";
				if ( bUsesAddrReg )  ss << "    float4 a0 = float4(0.0f);\n";
				if ( bUsesLoopReg )  ss << "    int aL = 0;\n";
				if ( bUsesPred )
				{
					for ( uint32_t i = 0; i < 4; ++i )
						if ( predMask & ( 1u << i ) )
							ss << "    bool4 p" << i << " = bool4(false);\n";
				}

				for ( uint32_t i = 0; i < 32; ++i )
				{
					if ( tempMask & ( 1u << i ) )
						ss << "    float4 r" << i << " = float4(0.0f);\n";
				}
				if ( res.majorVersion >= 3 )
				{
					for ( uint32_t i = 0; i < 32; ++i )
					{
						if ( declaredOutputs[i] != 0xFFFFFFFFu && (int32_t)i != vsPosOutReg )
							ss << "    float4 vsOutO" << i << " = float4(0.0f);\n";
					}
				}
				for ( const auto &d : constDefs )
					ss << "    " << d << "\n";
				ss << "\n";

				for ( const auto &l : bodyLines )
					ss << l << "\n";

				ss << "\n";
				if ( res.majorVersion >= 3 )
				{
					for ( uint32_t i = 0; i < 32; ++i )
					{
						uint32_t tok = declaredOutputs[i];
						if ( tok == 0xFFFFFFFFu || (int32_t)i == vsPosOutReg )
							continue;
						uint32_t usage = tok & d3d9tok::DCL_USAGE_MASK;
						uint32_t usageIdx = ( tok & d3d9tok::DCL_USAGEINDEX_MASK ) >> d3d9tok::DCL_USAGEINDEX_SHIFT;
						if ( usage == d3d9tok::USAGE_TEXCOORD && usageIdx < 16 )
							ss << "    out.oT" << usageIdx << " = vsOutO" << i << ";\n";
						else if ( usage == d3d9tok::USAGE_COLOR && usageIdx < 2 )
							ss << "    out.oD" << usageIdx << " = vsOutO" << i << ";\n";
						else if ( usage == d3d9tok::USAGE_FOG )
							ss << "    out.fog = vsOutO" << i << ".x;\n";
						else if ( usage == d3d9tok::USAGE_PSIZE )
							ss << "    out.pointSize = vsOutO" << i << ".x;\n";
					}
				}
				if ( bUsesFogOut )   ss << "    out.fog = vTempFog;\n";
				if ( bUsesPSizeOut ) ss << "    out.pointSize = vTempPSize;\n";

				if ( opts.bDoUserClipPlanes )
				{
					ss << "    out.clipDist[0] = (vsExtra.clipPlaneMask & 1u) ? dot(vTempPos, vsExtra.clipPlanes[0]) : 1.0f;\n";
					ss << "    out.clipDist[1] = (vsExtra.clipPlaneMask & 2u) ? dot(vTempPos, vsExtra.clipPlanes[1]) : 1.0f;\n";
				}
				// Metal clip-space Z is [0,1] and top-left Y is +1, IDENTICAL to Direct3D 9!
				// Apply optional half-pixel offset only if provided in posFixup.xy.
				ss << "    vTempPos.xy += vsExtra.posFixup.xy * vTempPos.w;\n";
				ss << "    out.position = vTempPos;\n";
				ss << "    return out;\n}\n";
			}
			else // Pixel Shader
			{
				res.entryPointName = "ps_main";
				if ( res.bUsesAlphaTest )
					ss << "constant int msAlphaMode [[function_constant(0)]];\n";
				ss << "struct PSExtra {\n"
				   << "    int4 i[16];\n"
				   << "    int b[16];\n"
				   << "    int alphaTestEnable;\n"
				   << "    int alphaTestFunc;\n"
				   << "    float alphaTestRef;\n"
				   << "    int srgbOutput;\n"
				   << "};\n\n";

				ss << "struct PSIn {\n"
				   << "    float4 position [[position]];\n";
				if ( bUsesVFace )
				{
					ss << "    bool frontFacing [[front_facing]];\n";
				}
				for ( uint32_t i = 0; i < 2; ++i )
				{
					if ( res.varyingColorMask & ( 1u << i ) )
					{
						ss << "    float4 oD" << i << " [[user(color" << i << ")]];\n";
					}
				}
				for ( uint32_t i = 0; i < 16; ++i )
				{
					if ( res.varyingTexCoordMask & ( 1u << i ) )
					{
						bool isCentroid = ( opts.centroidMask & ( 1u << i ) ) != 0;
						ss << "    float4 oT" << i << " [[user(texcoord" << i << ")"
						   << ( isCentroid ? ", centroid_perspective" : "" ) << "]];\n";
					}
				}
				ss << "};\n\n";

				if ( psColorOutMask == 0 )
					psColorOutMask = 1; // Always emit at least oC0

				ss << "struct PSOut {\n";
				for ( uint32_t i = 0; i < 4; ++i )
				{
					if ( psColorOutMask & ( 1u << i ) )
						ss << "    float4 c" << i << " [[color(" << i << ")]];\n";
				}
				if ( bWritesDepth )
				{
					ss << "    float depth [[depth(any)]];\n";
				}
				ss << "};\n\n";

				ss << "fragment PSOut ps_main(\n"
				   << "    PSIn in [[stage_in]],\n"
				   << "    constant float4 *pc [[buffer(0)]],\n"
				   << "    constant PSExtra &psExtra [[buffer(1)]]";

				for ( uint32_t i = 0; i < 16; ++i )
				{
					if ( usedSamplerMask & ( 1u << i ) )
					{
						const bool isShadow = ( samplerTypes[i] == kMetalSampler2D ) && ( ( opts.shadowDepthSamplerMask & ( 1 << i ) ) != 0 );
						const char *texType = "texture2d<float>";
						if ( isShadow ) texType = "depth2d<float>";
						else if ( samplerTypes[i] == kMetalSamplerCube ) texType = "texturecube<float>";
						else if ( samplerTypes[i] == kMetalSampler3D ) texType = "texture3d<float>";

						ss << ",\n    " << texType << " tex" << i << " [[texture(" << i << ")]]"
						   << ",\n    sampler smp" << i << " [[sampler(" << i << ")]]";
					}
				}
				ss << ")\n{\n";
				ss << "    PSOut out = {};\n";
				for ( uint32_t i = 0; i < 4; ++i )
				{
					if ( psColorOutMask & ( 1u << i ) )
						ss << "    float4 oC" << i << " = float4(0.0f);\n";
				}
				if ( bWritesDepth )
					ss << "    float oDepthVal = 0.0f;\n";

				if ( res.majorVersion >= 3 )
				{
					for ( uint32_t i = 0; i < 32; ++i )
					{
						uint32_t tok = declaredInputs[i];
						if ( tok == 0xFFFFFFFFu )
							continue;
						uint32_t usage = tok & d3d9tok::DCL_USAGE_MASK;
						uint32_t usageIdx = ( tok & d3d9tok::DCL_USAGEINDEX_MASK ) >> d3d9tok::DCL_USAGEINDEX_SHIFT;
						if ( usage == d3d9tok::USAGE_TEXCOORD && usageIdx < 16 )
							ss << "    float4 psInV" << i << " = in.oT" << usageIdx << ";\n";
						else if ( usage == d3d9tok::USAGE_COLOR && usageIdx < 2 )
							ss << "    float4 psInV" << i << " = in.oD" << usageIdx << ";\n";
					}
				}

				for ( uint32_t i = 0; i < 32; ++i )
				{
					if ( tempMask & ( 1u << i ) )
						ss << "    float4 r" << i << " = float4(0.0f);\n";
				}
				if ( bUsesLoopReg ) ss << "    int aL = 0;\n";
				if ( bUsesPred )
				{
					for ( uint32_t i = 0; i < 4; ++i )
						if ( predMask & ( 1u << i ) )
							ss << "    bool4 p" << i << " = bool4(false);\n";
				}
				for ( const auto &d : constDefs )
					ss << "    " << d << "\n";
				ss << "\n";

				for ( const auto &l : bodyLines )
					ss << l << "\n";

				// D3D9 Alpha Test (D3DCMP_NEVER=1 .. D3DCMP_ALWAYS=8)
				if ( psColorOutMask & 1u )
				{
					ss << "\n"
					   << "    int alphaMode = msAlphaMode < 0 ? psExtra.alphaTestFunc : msAlphaMode;\n"
					   << "    if (psExtra.alphaTestEnable != 0) {\n"
					   << "        float a = oC0.a;\n"
					   << "        float r = psExtra.alphaTestRef;\n"
					   << "        bool pass = true;\n"
					   << "        switch (alphaMode) {\n"
					   << "            case 1: pass = false; break;\n"
					   << "            case 2: pass = (a < r); break;\n"
					   << "            case 3: pass = (a == r); break;\n"
					   << "            case 4: pass = (a <= r); break;\n"
					   << "            case 5: pass = (a > r); break;\n"
					   << "            case 6: pass = (a != r); break;\n"
					   << "            case 7: pass = (a >= r); break;\n"
					   << "            default: pass = true; break;\n"
					   << "        }\n"
					   << "        if (!pass) discard_fragment();\n"
					   << "    }\n";
				}

				for ( uint32_t i = 0; i < 4; ++i )
				{
					if ( psColorOutMask & ( 1u << i ) )
						ss << "    out.c" << i << " = oC" << i << ";\n";
				}
				if ( bWritesDepth )
					ss << "    out.depth = oDepthVal;\n";
				ss << "    return out;\n}\n";
			}

			res.mslSource = ss.str();
		}
	};
} // anonymous namespace

bool TranslateDX9BytecodeToMSL(
	const uint32_t *pFunction,
	const DX9ToMSLOptions &options,
	DX9ToMSLResult &outResult )
{
	outResult = DX9ToMSLResult();
	if ( !pFunction )
	{
		outResult.errorMessage = "NULL D3D9 bytecode pointer";
		return false;
	}
	MSLTranslator tr( pFunction, options, outResult );
	return tr.Run( pFunction );
}
