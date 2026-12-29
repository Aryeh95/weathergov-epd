#include "../platformio/include/epd75_graph.h"
#include <cassert>
#include <cstdio>
#include <cstring>

static uint8_t a[96000], b[96000], saved[96000];

static void seed(int inside, int outside)
{
  memset(a, 0xff, sizeof a);
  memset(b, 0xff, sizeof b);
  for (int i=0; i<inside; ++i)
    b[(216+i/400)*200+90+(i%400)/4] &= ~(3 << (6-2*(i%4)));
  for (int i=0; i<outside; ++i)
    b[i/4] &= ~(3 << (6-2*(i%4)));
}

int main()
{
  seed(0,15000);
  assert(!g75::prepareGraph(a,b,15000));
  seed(8999,6001);
  assert(!g75::prepareGraph(a,b,15000));
  seed(9000,6000);
  assert(g75::prepareGraph(a,b,15000));
  seed(32000,0);
  assert(g75::prepareGraph(a,b,32000));
  seed(32001,0);
  assert(!g75::prepareGraph(a,b,32001));
  seed(20000,90000);
  assert(!g75::prepareGraph(a,b,110000));
  seed(15000,0);
  memset(a+300*200,0xaa,130*200);
  memset(b+300*200,0xaa,130*200);
  assert(!g75::prepareGraph(a,b,15000));

  // Repaint a whole grey bar next to the shifted pixels. Test all levels,
  // byte offsets and both sides of each plot boundary.
  seed(15000,0);
  for (int y=299; y<436; ++y)
    for (int x=0; x<200; ++x)
      a[y*200+x]=b[y*200+x]=y%2 ? 0x1b : 0xe4;
  memcpy(saved,b,sizeof b);
  assert(g75::prepareGraph(a,b,15000));
  assert(!memcmp(saved,b,sizeof b));
  int active=0;
  for (int y=0; y<480; ++y)
    for (int x=0; x<800; ++x)
    {
      int idx=y*200+x/4, shift=6-2*(x%4);
      int from=(a[idx]>>shift)&3, to=(b[idx]>>shift)&3;
      bool fill=x>=350 && y>=216 && y<434 && (to==1 || to==2);
      bool changed=y>=216 && (y-216)*400+x-360<15000 && x>=360 && x<760;
      assert((from!=to)==(fill || changed));
      active += from!=to;
    }

  for (const auto &row:g75::graphLut)
    assert(row[1]+row[2]+row[3]+row[4]==43 && row[5]==1);
  const char *expected[]={"0","0","212","021","20","0"};
  for (int r=0;r<6;r++)
    for (int j=0;j<4;j++)
      if (g75::graphLut[r][1+j])
        assert(((g75::graphLut[r][0]>>(6-2*j))&3)==expected[r][j]-'0');
  printf("PASS: graph mask, limits, LUT phases and unchanged target. 15000 changed, %d driven.\n",active);
}
