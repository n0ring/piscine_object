#pragma once

#include "Train.hpp"
#include <map>

struct TravelSample
{
	Seconds elapsed;
	Index from;
	Index to;
	double remaining;
	double railLength;
	double position;
	double blocker;
	std::string state;
};

class ITravelObserver
{
public:
	virtual ~ITravelObserver() {}
	virtual void update(const Train &train, const TravelSample &sample) = 0;
	virtual void finish(const Train &train, Seconds elapsed) = 0;
};

class ResultWriter : public ITravelObserver
{
public:
	explicit ResultWriter(const Network &network);
	void update(const Train &train, const TravelSample &sample) override;
	void finish(const Train &train, Seconds elapsed) override;

private:
	const Network &m_network;
	std::map<Index, std::vector<TravelSample> > m_samples;
};

std::string formatTime(Seconds elapsed, const char *suffix = "");
