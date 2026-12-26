#include "Train.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

Motion::Motion(const Train &train, const Rail &rail)
	: m_length(rail.length), m_acceleration(train.acceleration),
	  m_braking(train.braking)
{
	const double distanceFactor = 1.0 / m_acceleration + 1.0 / m_braking;
	m_speed = std::min(rail.speedLimit, std::sqrt(2.0 * m_length / distanceFactor));
	m_accelerationEnd = m_speed / m_acceleration;
	const double rampDistance = 0.5 * m_speed * m_speed * distanceFactor;
	m_brakingStart = m_accelerationEnd
		+ std::max(0.0, m_length - rampDistance) / m_speed;
	m_duration = m_brakingStart + m_speed / m_braking;
	if (!std::isfinite(m_duration) || m_duration <= 0.0)
		throw std::runtime_error("invalid motion profile for " + train.name);
}

double Motion::duration() const
{
	return m_duration;
}

double Motion::position(double elapsed) const
{
	if (elapsed <= 0.0)
		return 0.0;
	if (elapsed <= m_accelerationEnd)
		return 0.5 * m_acceleration * elapsed * elapsed;
	if (elapsed < m_brakingStart)
		return m_speed * (elapsed - 0.5 * m_accelerationEnd);
	const double remaining = std::max(0.0, m_duration - elapsed);
	return std::max(0.0, m_length - 0.5 * m_braking * remaining * remaining);
}

const char *Motion::state(double elapsed) const
{
	if (elapsed < 0.0)
		return "Rail event";
	if (elapsed < m_accelerationEnd)
		return "Speed up";
	if (elapsed < m_brakingStart)
		return "Maintain";
	if (elapsed < m_duration)
		return "Braking";
	return "Stopped";
}

double Motion::accelerationEnd() const
{
	return m_accelerationEnd;
}

double Motion::brakingStart() const
{
	return m_brakingStart;
}
