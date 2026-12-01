/*
 * Availability probe must never crash when the Vulkan loader is absent.
 *
 * Set RIGOR_EXPECT_NO_VULKAN=1 (CI job that hides the loader) to require the
 * unavailable status instead of accepting either outcome.
 */
#include "rigor.h"

#include <stdio.h>
#include <stdlib.h>

int main(void) {
  RigorStatus st = rigor_probe(RIGOR_FLAG_FAST);
  printf("loader    : %s (%d)\n", st == RIGOR_OK ? "available" : "unavailable",
         (int)st);

  const char *expect = getenv("RIGOR_EXPECT_NO_VULKAN");
  if (expect && expect[0] == '1' && st == RIGOR_OK) {
    printf("loader    : FAIL (expected no Vulkan)\n");
    return 1;
  }
  return 0;
}
