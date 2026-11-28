#pragma once

#include <algorithm>

/**
	What time it is, and how far this draw moves everything on.

	Both sound trivial and neither is, because the FFGL host says nothing about
	either. Everything that moves with time in spasis -- the meter ballistics
	and the persistence -- takes its step from here, so this is the one place
	that has to be right about the host.

	### What unit is the host's clock in?

	Resolume sends MILLISECONDS; the offline harness, and any host that reads
	the header's silence as SI, sends seconds. So the unit is measured rather
	than guessed: the host's step is compared against steady_clock's, and the
	ratio is about 1 for seconds and about 1000 for milliseconds with nothing
	plausible in between. Four frames have to agree, so one odd frame at load
	cannot decide it, and until they do everything runs on the wall clock --
	wrong in origin, right in rate.

	This replaced a guess from the size of ONE step (1 ms..0.5 meant seconds,
	2..500 meant milliseconds), and one step decided it for ever. A seconds host
	that stalled three seconds loading a composition locked to milliseconds and
	ran a thousand times slow; a milliseconds host whose first two calls came a
	fraction of a millisecond apart locked to seconds and ran a thousand times
	fast; and until it decided it assumed seconds, which is the wrong answer for
	the one host everybody actually uses.

	### Is this a new frame at all?

	Resolume renders the same instant more than once per frame -- the preview,
	the output, a thumbnail -- and SetTime repeats with the same time. That is
	one frame drawn several times, not several frames. The plugin used to keep
	the last step and reuse it, so every one of those draws decayed the
	persistence and deposited the trace again, and the meters fell once per
	draw: in Arena the trails were a fraction of the length they were set to,
	brighter than intended, and the falloff ran several times fast. A repeat
	now steps by zero and the caller redraws what is already there.

	Only a short run of them, though. More than kMaxRepeats in a row is not one
	instant drawn for several views, it is a clock that has stopped -- a host
	that never advances it, or a paused transport -- and the audio is live
	whatever the transport is doing. Past that every draw counts again, with
	the last real step, which is how the plugin behaved before repeats were
	detected at all.
*/
namespace spasis
{
class HostClock
{
public:
	/// The furthest one draw may move the ballistics and the persistence. A
	/// host that seeks, loops or drops a second of frames must not advance the
	/// display by the whole gap: it would jump to silence and climb back.
	static constexpr double kMaxStep = 0.25;

	/// Frames that must agree before the host's unit is settled.
	static constexpr int kVotesNeeded = 4;

	/// Closer than this to the last frame is the same instant drawn again. Half
	/// a millisecond is 2000 fps, which no real frame rate reaches.
	static constexpr double kRepeatSeconds = 0.0005;

	/// More repeats in a row than any host draws one instant for.
	static constexpr int kMaxRepeats = 8;

	/// One draw. `hostTime` is what the host last passed to SetTime, or
	/// negative if it has passed nothing yet; `wallNow` is steady-clock
	/// seconds. Taking the wall clock as an argument is what lets the harness
	/// play a host at any speed without sleeping.
	void update( double hostTime, double wallNow )
	{
		if( wallStart_ < 0.0 )
			wallStart_ = wallNow;

		if( scale_ == 0.0 && hostTime >= 0.0 && lastRaw_ >= 0.0 && lastWall_ >= 0.0 )
		{
			const double hostDelta = hostTime - lastRaw_;
			const double wallDelta = wallNow - lastWall_;

			// A paused host, a looping clip, a repeat or two calls too close
			// together to time says nothing about the unit, so it gets no vote.
			if( hostDelta > 0.0 && wallDelta >= 0.0005 )
			{
				const double ratio = hostDelta / wallDelta;
				if( ratio > 0.1 && ratio < 10.0 )
					++secondsVotes_;
				else if( ratio > 100.0 && ratio < 10000.0 )
					++millisVotes_;

				if( secondsVotes_ >= kVotesNeeded || millisVotes_ >= kVotesNeeded )
					scale_ = millisVotes_ > secondsVotes_ ? 0.001 : 1.0;
			}
		}
		if( hostTime >= 0.0 )
			lastRaw_ = hostTime;
		lastWall_ = wallNow;

		const bool   fromHost = hostTime >= 0.0 && scale_ != 0.0;
		const double now      = fromHost ? hostTime * scale_ : wallNow - wallStart_;

		// The draw on which the unit is settled moves the clock from wall time
		// since load onto the host's own timeline, which is a step of however
		// long the composition has been running. It is not a frame of anything,
		// so it counts as an ordinary one rather than as a 0.25 s lurch.
		const bool switched = lastNow_ >= 0.0 && fromHost != fromHost_;
		fromHost_           = fromHost;

		repeated_      = false;
		float interval = lastInterval_;
		if( lastNow_ >= 0.0 && !switched )
		{
			const double step = now - lastNow_;
			if( step >= 0.0 && step < kRepeatSeconds )
			{
				// Past kMaxRepeats this is a stopped clock: the draw counts,
				// with the last real step.
				repeated_ = ++repeatRun_ <= kMaxRepeats;
			}
			else
			{
				repeatRun_ = 0;
				// Backwards is a loop or a scrub: the frame still happened,
				// just not on this timeline, so it gets the last real step.
				if( step > 0.0 )
					interval = (float)std::min( kMaxStep, step );
			}
		}

		if( repeated_ )
		{
			interval_ = 0.0f;
			return;   // not moved on, so a run of repeats cannot creep into a frame
		}
		interval_     = interval;
		lastInterval_ = interval;
		lastNow_      = now;
		now_          = now;
	}

	/// Seconds, normalised. The same instant on a repeat.
	double now() const { return now_; }

	/// Seconds this draw moves everything on by: zero on a repeat, never more
	/// than kMaxStep.
	float interval() const { return interval_; }

	/// The same instant drawn again. Draw what is there; deposit nothing.
	bool repeated() const { return repeated_; }

	/// 1.0 for a seconds host, 0.001 for a milliseconds host, 0.0 undecided.
	double scale() const { return scale_; }

	/// Declare the unit instead of measuring it. The harness renders as fast
	/// as the GPU allows, so the measurement -- host time against real time --
	/// has nothing meaningful to compare.
	void setScaleForTest( double scale ) { scale_ = scale; }

private:
	double scale_        = 0.0;
	int    secondsVotes_ = 0;
	int    millisVotes_  = 0;
	double lastRaw_      = -1.0;
	double lastWall_     = -1.0;
	double wallStart_    = -1.0;
	bool   fromHost_     = false;

	double now_          = 0.0;
	double lastNow_      = -1.0;
	float  interval_     = 1.0f / 60.0f;
	float  lastInterval_ = 1.0f / 60.0f;
	int    repeatRun_    = 0;
	bool   repeated_     = false;
};

} // namespace spasis
