#include "ExploreMode.h"

namespace
{
	bool bExploringHouse = false;
}

const TCHAR* ExploreMode::Option()
{
	return TEXT("Explore");
}

bool ExploreMode::IsActive()
{
	return bExploringHouse;
}

void ExploreMode::SetActive(bool bExploring)
{
	bExploringHouse = bExploring;
}
