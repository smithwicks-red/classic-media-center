/* mc_prov_fixture.h -- (0.7a) provider 2 "fixture": HOST TESTS ONLY,
   never in the CodeWarrior project. Canned search + item JSON (no
   network); its media URLs are mcp_fixture_base + a path. */
#ifndef MC_PROV_FIXTURE_H
#define MC_PROV_FIXTURE_H
#include "mc_provider.h"
extern const McProvider mc_prov_fixture;
extern const char *mcp_fixture_base;   /* default "http://localhost" */
#endif
