// Shader translation regressions that a successful MSL compile cannot catch.
#include "../dx9asmtomsl.h"
#include <cstdio>
#include <string>

static bool CheckComparisons()
{
	// D3D9 encodes the comparison in bits 16..18. Using bits 18..20
	// inverted the test that selects the lightmapped shadow calculation.
	const char *ops[] = { "", ">", "==", ">=", "<", "!=", "<=" };
	for ( uint32_t op = 1; op <= 6; ++op )
	{
		const uint32_t code[] = {
			0xffff0300, // ps_3_0
			0x02000029 | ( op << 16 ), 0x80000000, 0x80550001, // ifc r0.x, r1.y
			0x01000026, 0xf0e40000, // rep i0
			0x0200002d | ( op << 16 ), 0x80aa0002, 0x80ff0003, // breakc r2.z, r3.w
			0x00000027, 0x0000002b, 0x0000ffff // endrep, endif, end
		};
		DX9ToMSLResult shader;
		if ( !TranslateDX9BytecodeToMSL( code, DX9ToMSLOptions(), shader ) ||
		     shader.mslSource.find( std::string( "if (r0.x " ) + ops[op] + " r1.y) {" ) == std::string::npos ||
		     shader.mslSource.find( std::string( "if (r2.z " ) + ops[op] + " r3.w) break;" ) == std::string::npos )
		{
			std::fprintf( stderr, "Incorrect comparison %s\n%s\n", ops[op], shader.mslSource.c_str() );
			return false;
		}
	}
	return true;
}

int main()
{
	if ( !CheckComparisons() )
		return 1;

	// SM3 source operands with relative addressing carry an extra DWORD.
	// Place them before, between, and after ordinary operands, and repeat
	// the same base register with different indices in one instruction.
	const uint32_t code[] = {
		0xfffe0300, // vs_3_0
		0x05000004, 0x800f0000, 0xa0e4203a, 0xb0550000, 0x80000001, 0x80e40002,
		0x05000004, 0x800f0001, 0x80550002, 0xa0e4203b, 0xb0aa0000, 0x80e40000,
		0x04000002, 0x800f0002, 0x80e40000, 0xa0e4203c, 0xb0000000,
		0x05000002, 0x800f0003, 0xa0e4203a, 0xb0000000, 0xa0e4203a, 0xb0550000,
		0x02000001, 0x800f0004, 0x80e40003,
		0x0000ffff
	};
	DX9ToMSLResult shader;
	if ( !TranslateDX9BytecodeToMSL( code, DX9ToMSLOptions(), shader ) )
	{
		std::fprintf( stderr, "Translation failed: %s\n", shader.errorMessage.c_str() );
		return 1;
	}
	const char *expected[] = {
		"r0 = fma(vc[clamp(int(a0.y) + 58, 0, 255)], r1.x, r2);",
		"r1 = fma(r2.y, vc[clamp(int(a0.z) + 59, 0, 255)], r0);",
		"r2 = (r0 + vc[clamp(int(a0.x) + 60, 0, 255)]);",
		"r3 = (vc[clamp(int(a0.x) + 58, 0, 255)] + vc[clamp(int(a0.y) + 58, 0, 255)]);",
		"r4 = r3;"
	};
	for ( const char *line : expected )
	{
		if ( shader.mslSource.find( line ) == std::string::npos )
		{
			std::fprintf( stderr, "Missing %s\n%s\n", line, shader.mslSource.c_str() );
			return 1;
		}
	}
	return shader.highWaterFloat == 256 ? 0 : 1;
}
