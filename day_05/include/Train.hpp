#pragma once

#include "Network.hpp"
#include <cstdint>

typedef std::int64_t Seconds;

struct Train
{
	Index id;
	std::string name;
	double acceleration;
	double braking;
	Index from;
	Index to;
	Seconds departure;
	Seconds stop;
};

class Motion
{
public:
	Motion(const Train &train, const Rail &rail);
	double duration() const;
	double position(double elapsed) const;
	const char *state(double elapsed) const;
	double accelerationEnd() const;
	double brakingStart() const;

private:
	double m_length;
	double m_acceleration;
	double m_braking;
	double m_speed;
	double m_accelerationEnd;
	double m_brakingStart;
	double m_duration;
};
