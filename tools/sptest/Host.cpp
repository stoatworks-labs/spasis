/**
	The plugin, driven the way a host drives it.

	Everything else in the harness calls the analysis, the builder and the
	canvas directly. This calls SpasisPlugin itself -- InitGL, SetTime, the FFT
	buffer, ProcessOpenGL into a host framebuffer -- because the bugs it exists
	for lived in the joins between those parts, where no direct call reaches:
	what the host does with the pixels it is handed, a host that draws one
	instant several times, and the unit of the host's clock.

	The signal is the host's own. Audio Input stays on "Resolume (mono)" and the
	FFT buffer is written the way a host writes it, so nothing here opens a
	device. That path draws Tonal Balance and leaves the three directional
	displays empty on purpose (see Frame.h); the persistence, the ballistics
	and the composite are the same code for all four.
*/
#include "../../source/Spasis.h"

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace spasis;

CGLContextObj createContext();
bool          writePng( const std::string& path, int width, int height, const std::vector< unsigned char >& rgba );

namespace
{
/// FindParamInfo is protected on the SDK's manager, and the harness sets
/// parameters by the name the host shows rather than by an id that can move.
class Probe : public SpasisPlugin
{
public:
	explicit Probe( Display display ) : SpasisPlugin( display ) {}

	bool set( const std::string& name, float value )
	{
		for( unsigned int id = 0; id < PT_COUNT; ++id )
		{
			const ParamInfo* info = FindParamInfo( id );
			if( info != nullptr && info->name == name )
				return SetFloatParameter( id, value ) == FF_SUCCESS;
		}
		return false;
	}
};

struct Setting
{
	std::string name;
	float       value;
};

struct Drive
{
	Display display = Display::Balance;
	int     frames  = 60;
	int     repeat  = 1;      ///< draws per instant: Resolume's preview, output, thumbnail
	double  fps     = 60.0;
	int     width   = 320;
	int     height  = 180;
	std::vector< Setting > sets;
};

/**
	The host's FFT buffer for frame `f`: a peak sweeping up the spectrum over a
	floor, then silence for the last six frames. So the picture at the end is
	mid-fall -- trails still decaying, meters still releasing -- which is where
	a step taken per draw rather than per frame shows. A still spectrum would
	prove nothing: every draw of it is the same picture however often it is
	drawn.
*/
void programme( int f, int frames, float bins[ kHostFFTBins ] )
{
	const int silentFrom = std::max( 1, frames - 6 );
	for( int i = 0; i < kHostFFTBins; ++i )
	{
		if( f >= silentFrom )
		{
			bins[ i ] = 0.0f;
			continue;
		}
		const float centre = 6.0f + 50.0f * (float)f / (float)silentFrom;
		const float d      = ( (float)i - centre ) / 3.0f;
		bins[ i ]          = 0.02f + 0.45f * std::exp( -0.5f * d * d ) + 0.15f * std::exp( -0.5f * (float)i );
	}
}

void feed( Probe& plugin, const float bins[ kHostFFTBins ] )
{
	for( int i = 0; i < kHostFFTBins; ++i )
		plugin.SetParamElementValue( PT_FFT, (unsigned int)i, bins[ i ] );
}

struct Target
{
	GLuint texture = 0;
	GLuint fbo     = 0;
	int    width   = 0;
	int    height  = 0;
};

/// RGBA8, like the texture Resolume hands a source to draw into.
Target makeTarget( int width, int height )
{
	Target target;
	target.width  = width;
	target.height = height;
	glGenTextures( 1, &target.texture );
	glBindTexture( GL_TEXTURE_2D, target.texture );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
	glGenFramebuffers( 1, &target.fbo );
	glBindFramebuffer( GL_FRAMEBUFFER, target.fbo );
	glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0 );
	glBindFramebuffer( GL_FRAMEBUFFER, 0 );
	glBindTexture( GL_TEXTURE_2D, 0 );
	return target;
}

void releaseTarget( Target& target )
{
	glDeleteFramebuffers( 1, &target.fbo );
	glDeleteTextures( 1, &target.texture );
	target = Target();
}

/// One draw, as the host makes it: its framebuffer bound, its viewport set,
/// cleared to transparent.
bool draw( Probe& plugin, const Target& target )
{
	glBindFramebuffer( GL_FRAMEBUFFER, target.fbo );
	glViewport( 0, 0, target.width, target.height );
	glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );
	glClear( GL_COLOR_BUFFER_BIT );

	ProcessOpenGLStruct process = {};
	process.numInputTextures    = 0;
	process.inputTextures       = nullptr;
	process.HostFBO             = target.fbo;
	return plugin.ProcessOpenGL( &process ) == FF_SUCCESS;
}

std::vector< unsigned char > readBack( const Target& target )
{
	std::vector< unsigned char > pixels( (size_t)target.width * target.height * 4 );
	glBindFramebuffer( GL_FRAMEBUFFER, target.fbo );
	glReadPixels( 0, 0, target.width, target.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
	glBindFramebuffer( GL_FRAMEBUFFER, 0 );
	return pixels;
}

bool initPlugin( Probe& plugin, const Drive& drive, const Target& target )
{
	glBindFramebuffer( GL_FRAMEBUFFER, target.fbo );
	glViewport( 0, 0, target.width, target.height );
	FFGLViewportStruct viewport = { 0, 0, (GLuint)target.width, (GLuint)target.height };
	if( plugin.InitGL( &viewport ) != FF_SUCCESS )
		return false;
	for( const Setting& s : drive.sets )
		if( !plugin.set( s.name, s.value ) )
		{
			std::fprintf( stderr, "no parameter called \"%s\"\n", s.name.c_str() );
			return false;
		}
	// Seconds, said out loud: see setClockScaleForTest.
	plugin.setClockScaleForTest( 1.0 );
	return true;
}

/// Drive a whole take and return the last draw's pixels, bottom row first.
/// Empty on failure.
std::vector< unsigned char > run( const Drive& drive )
{
	Target target = makeTarget( drive.width, drive.height );
	Probe  plugin( drive.display );
	std::vector< unsigned char > pixels;

	if( initPlugin( plugin, drive, target ) )
	{
		float bins[ kHostFFTBins ];
		bool  ok = true;
		for( int f = 0; f < drive.frames && ok; ++f )
		{
			programme( f, drive.frames, bins );
			feed( plugin, bins );

			// The same instant drawn again, clock and spectrum unchanged, which
			// is what Resolume does for its preview, its output and a thumbnail.
			for( int pass = 0; pass < drive.repeat && ok; ++pass )
			{
				plugin.SetTime( (double)f / drive.fps );
				ok = draw( plugin, target );
			}
		}
		if( ok )
			pixels = readBack( target );
	}
	plugin.DeInitGL();
	releaseTarget( target );
	return pixels;
}

const char* displayName( Display display )
{
	switch( display )
	{
	case Display::Field:   return "Field";
	case Display::Rose:    return "Rose";
	case Display::Width:   return "Width";
	case Display::Balance: return "Tonal";
	}
	return "?";
}

/// The foreground the plugin draws with at its default Hue, Saturation and
/// Brightness (0.5, 0.65, 1.0), worked by hand rather than by calling the
/// plugin's own conversion: a check that borrows the code it checks agrees
/// with it whatever it does.
constexpr float kDefaultForeground[ 3 ] = { 0.35f, 1.0f, 1.0f };

int report( bool ok, const char* what, int& checks )
{
	++checks;
	std::printf( "  %s  %s\n", ok ? "ok  " : "FAIL", what );
	return ok ? 0 : 1;
}
} // namespace

//---------------------------------------------------------------------------
/**
	A source's pixels are read STRAIGHT.

	Measured in Arena 7.29: a source writing 0.5-alpha white premultiplied
	reads back 64/255, not 128 -- its alpha applied a second time. The
	composite used to write premultiplied colour, and at the default
	Background of 0 every soft pixel of the trace, which is all of its
	persistence, came out darkened by its alpha squared.

	So: the default plugin over Background 0, and every pixel that is neither
	empty nor solid must carry the trace's own colour, undarkened, with the
	partial coverage in its alpha alone.
*/
int checkAlpha( int& checks )
{
	CGLContextObj context = createContext();
	if( context == nullptr )
	{
		std::puts( "  could not create a 4.1 core context" );
		return 1;
	}

	Drive drive;
	drive.width  = 480;
	drive.height = 270;
	const std::vector< unsigned char > pixels = run( drive );

	CGLSetCurrentContext( nullptr );
	CGLDestroyContext( context );

	if( pixels.empty() )
		return report( false, "the plugin drew", checks );

	// Partial coverage, well clear of the rounding at either end.
	int    partial  = 0;
	double sum      = 0.0;
	double worst    = 1.0e9;
	double hueWorst = 0.0;
	for( size_t i = 0; i < pixels.size(); i += 4 )
	{
		const int a = pixels[ i + 3 ];
		if( a < 26 || a > 230 )
			continue;
		++partial;
		// The default foreground's green and blue are both full, so either
		// is the fraction of the trace's own colour the pixel carries.
		const double carried = pixels[ i + 1 ] / 255.0;
		sum += carried;
		worst = std::min( worst, carried );
		// And the hue is the trace's, not something darker or greyer.
		if( pixels[ i + 1 ] > 0 )
			hueWorst = std::max( hueWorst, std::fabs( pixels[ i ] / (double)pixels[ i + 1 ] - kDefaultForeground[ 0 ] ) );
	}

	const double mean = partial > 0 ? sum / partial : 0.0;
	std::printf( "   %d pixels at partial alpha over Background 0: they carry %.3f of the trace's colour "
	             "on average, %.3f at worst (straight wants 1.000)\n",
	             partial, mean, partial > 0 ? worst : 0.0 );

	int bad = 0;
	// Too few soft pixels and the check is looking at nothing.
	bad += report( partial >= 200, "the trace has a soft edge to look at", checks );
	bad += report( partial > 0 && worst >= 0.98, "a soft pixel carries the trace's own colour, undarkened", checks );
	bad += report( partial > 0 && hueWorst <= 0.02, "and its hue, red to green as the foreground has it", checks );
	return bad;
}

//---------------------------------------------------------------------------
/**
	The same instant drawn three times is still one frame.

	Resolume renders one instant for its preview, its output and a thumbnail,
	with SetTime unchanged in between. Before 0.1.3 the plugin reused the last
	frame's interval on every one of those draws, so each decayed the
	persistence and deposited the trace again, and the meters fell once per
	draw: trails a fraction of their set length, brighter than intended, and a
	release running several times fast. Drawn once and drawn three times must
	now be the same picture to the byte.
*/
int checkRepeat( int& checks )
{
	CGLContextObj context = createContext();
	if( context == nullptr )
	{
		std::puts( "  could not create a 4.1 core context" );
		return 1;
	}

	struct Case
	{
		Display              display;
		const char*          label;
		std::vector< Setting > sets;
	};
	const Case cases[] = {
		{ Display::Balance, "scope", {} },
		{ Display::Balance, "bars, long persistence", { { "Style", 1.0f }, { "Persistence", 0.95f } } },
		{ Display::Balance, "particles, short persistence", { { "Style", 2.0f }, { "Persistence", 0.15f } } },
		{ Display::Balance, "raster, opaque background", { { "Shape", 2.0f }, { "Background", 1.0f } } },
		{ Display::Field, "the empty directional view", {} },
	};

	int bad = 0;
	for( const Case& c : cases )
	{
		Drive once;
		once.display = c.display;
		once.sets    = c.sets;
		Drive thrice = once;
		thrice.repeat = 3;

		const std::vector< unsigned char > a = run( once );
		const std::vector< unsigned char > b = run( thrice );
		if( a.empty() || b.empty() || a.size() != b.size() )
		{
			bad += report( false, "the plugin drew", checks );
			continue;
		}

		int    differ = 0, worst = 0;
		double litA = 0.0, litB = 0.0;
		for( size_t i = 0; i < a.size(); i += 4 )
		{
			int d = 0;
			for( int k = 0; k < 4; ++k )
				d = std::max( d, std::abs( (int)a[ i + k ] - (int)b[ i + k ] ) );
			if( d > 0 )
				++differ;
			worst = std::max( worst, d );
			// The light that reaches the screen over black: green, the
			// foreground's brightest channel, weighted by its coverage.
			litA += a[ i + 1 ] * a[ i + 3 ] / 255.0;
			litB += b[ i + 1 ] * b[ i + 3 ] / 255.0;
		}

		char what[ 160 ];
		std::snprintf( what, sizeof( what ), "%s, %s: drawn once and three times are one picture", displayName( c.display ), c.label );
		bad += report( differ == 0, what, checks );
		std::printf( "         %d pixels differ, by up to %d; light on screen %.0f once, %.0f thrice\n",
		             differ, worst, litA / 255.0, litB / 255.0 );
	}

	/*
		...but not for ever. A clock that never moves past its first value --
		a host that never advances it, or a paused transport -- is not one
		instant drawn for several views, and the audio is live whatever the
		transport is doing. Past a short run every draw counts again, so the
		picture still follows the signal. Without the cap a stuck clock would
		freeze the display on its first frame.
	*/
	{
		Target target = makeTarget( 320, 180 );
		Probe  plugin( Display::Balance );
		Drive  drive;
		std::vector< unsigned char > early, late;
		bool ok = initPlugin( plugin, drive, target );
		float bins[ kHostFFTBins ];
		for( int n = 0; n < 40 && ok; ++n )
		{
			programme( n, 60, bins );
			feed( plugin, bins );
			plugin.SetTime( 5.0 );
			ok = draw( plugin, target );
			if( n == 30 )
				early = readBack( target );
		}
		if( ok )
			late = readBack( target );
		plugin.DeInitGL();
		releaseTarget( target );

		int differ = 0;
		for( size_t i = 0; i < early.size() && i < late.size(); ++i )
			differ += early[ i ] != late[ i ];
		bad += report( ok && differ > 0, "a clock stuck at one time still animates past the repeat limit", checks );
	}

	CGLSetCurrentContext( nullptr );
	CGLDestroyContext( context );
	return bad;
}

//---------------------------------------------------------------------------
/**
	The host clock's unit, through SetTime, against the real clock.

	The offline half (`--clock` in Invariants.cpp) plays every host shape into
	HostClock with a synthetic wall clock. This half is the join: the plugin's
	own SetTime and ProcessOpenGL, measured against steady_clock for real, with
	a host that sends milliseconds -- which is to say Resolume -- and whose
	first two calls arrive a fraction of a millisecond apart while it is still
	loading. The old single-step guess took that 0.3 for seconds and ran a
	thousand times fast for the life of the instance; every frame then hit the
	0.25 s cap, so the persistence was gone in a frame and the meters dropped
	like stones.
*/
int checkHostClock( int& checks )
{
	CGLContextObj context = createContext();
	if( context == nullptr )
	{
		std::puts( "  could not create a 4.1 core context" );
		return 1;
	}

	Target target = makeTarget( 160, 90 );
	Probe  plugin( Display::Balance );
	glBindFramebuffer( GL_FRAMEBUFFER, target.fbo );
	glViewport( 0, 0, target.width, target.height );
	FFGLViewportStruct viewport = { 0, 0, (GLuint)target.width, (GLuint)target.height };
	bool ok = plugin.InitGL( &viewport ) == FF_SUCCESS;

	// Milliseconds since the composition started, as Resolume sends them.
	double host = 734512.0;
	plugin.SetTime( host );
	ok = ok && draw( plugin, target );
	host += 0.3;
	plugin.SetTime( host );
	ok = ok && draw( plugin, target );

	// Then 50 fps, in real time: the frames are 20 ms of host time apart and
	// 20 ms of wall time apart, because the harness waits for them to be.
	float steady = 0.0f;
	for( int f = 0; f < 8 && ok; ++f )
	{
		std::this_thread::sleep_for( std::chrono::milliseconds( 20 ) );
		host += 20.0;
		plugin.SetTime( host );
		ok     = draw( plugin, target );
		steady = plugin.frameIntervalForTest();
	}
	const double scale = plugin.clockScaleForTest();

	plugin.DeInitGL();
	releaseTarget( target );
	CGLSetCurrentContext( nullptr );
	CGLDestroyContext( context );

	std::printf( "   a milliseconds host that stuttered at load: unit %g, a 20 ms frame steps %.4f s\n", scale, steady );
	int bad = 0;
	bad += report( ok && scale == 0.001, "read as milliseconds, not settled by the stutter", checks );
	bad += report( ok && std::fabs( steady - 0.020f ) < 0.0005f, "a 20 ms frame moves the display on by 20 ms", checks );
	return bad;
}

//---------------------------------------------------------------------------
/**
	One take, written as a PNG, for looking at and for tools/verify.sh.

	  sptest --frame <out.png> [--display field|rose|width|tonal] [--frames N]
	                 [--repeat N] [--fps F] [--size W H] [--set Name=value]...

	`--set` takes the name the host shows and the value it sends: 0..1 for a
	slider, the element's value for a menu (Style=1 is Bars). `--repeat` draws
	every instant N times at one time, as Resolume does.
*/
int renderFrame( int argc, char** argv )
{
	if( argc < 3 )
	{
		std::fprintf( stderr, "usage: sptest --frame <out.png> [options]\n" );
		return 1;
	}
	const std::string out = argv[ 2 ];

	Drive drive;
	for( int i = 3; i < argc; ++i )
	{
		const std::string arg     = argv[ i ];
		const bool        hasNext = i + 1 < argc;
		if( arg == "--display" && hasNext )
		{
			const std::string name = argv[ ++i ];
			if( name == "field" )
				drive.display = Display::Field;
			else if( name == "rose" )
				drive.display = Display::Rose;
			else if( name == "width" )
				drive.display = Display::Width;
			else if( name == "tonal" || name == "balance" )
				drive.display = Display::Balance;
			else
			{
				std::fprintf( stderr, "unknown display '%s'\n", name.c_str() );
				return 1;
			}
		}
		else if( arg == "--frames" && hasNext )
			drive.frames = std::atoi( argv[ ++i ] );
		else if( arg == "--repeat" && hasNext )
			drive.repeat = std::atoi( argv[ ++i ] );
		else if( arg == "--fps" && hasNext )
			drive.fps = std::atof( argv[ ++i ] );
		else if( arg == "--size" && i + 2 < argc )
		{
			drive.width  = std::atoi( argv[ ++i ] );
			drive.height = std::atoi( argv[ ++i ] );
		}
		else if( arg == "--set" && hasNext )
		{
			const std::string pair = argv[ ++i ];
			const size_t      eq   = pair.find( '=' );
			if( eq == std::string::npos )
			{
				std::fprintf( stderr, "--set wants Name=value, not '%s'\n", pair.c_str() );
				return 1;
			}
			drive.sets.push_back( { pair.substr( 0, eq ), (float)std::atof( pair.c_str() + eq + 1 ) } );
		}
		else
		{
			std::fprintf( stderr, "unknown option '%s'\n", arg.c_str() );
			return 1;
		}
	}
	if( drive.frames <= 0 || drive.repeat <= 0 || drive.fps <= 0.0 || drive.width <= 0 || drive.height <= 0 )
	{
		std::fprintf( stderr, "frames, repeat, fps and size must all be positive\n" );
		return 1;
	}

	CGLContextObj context = createContext();
	if( context == nullptr )
	{
		std::fprintf( stderr, "could not create a 4.1 core context\n" );
		return 1;
	}
	const std::vector< unsigned char > pixels = run( drive );
	CGLSetCurrentContext( nullptr );
	CGLDestroyContext( context );
	if( pixels.empty() )
		return 1;

	// GL reads bottom-up; PNG is top-down.
	std::vector< unsigned char > flipped( pixels.size() );
	const size_t row = (size_t)drive.width * 4;
	for( int y = 0; y < drive.height; ++y )
		std::memcpy( flipped.data() + (size_t)y * row, pixels.data() + (size_t)( drive.height - 1 - y ) * row, row );
	if( !writePng( out, drive.width, drive.height, flipped ) )
	{
		std::fprintf( stderr, "could not write %s\n", out.c_str() );
		return 1;
	}
	std::printf( "  %s: %d frames, each drawn %d time%s\n", out.c_str(), drive.frames, drive.repeat,
	             drive.repeat == 1 ? "" : "s" );
	return 0;
}
