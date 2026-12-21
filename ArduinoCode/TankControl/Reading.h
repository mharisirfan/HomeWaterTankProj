#pragma once
#include <math.h>
#include <string.h>
#include <cJSON.h>

// TankLocal /reading reports distance and depth in cm to one decimal place.
struct Reading {
  unsigned ageMs = 0;
  int level = -1, distanceMm = 0, depthMm = 0;
  bool parse(const char *body) {
    level = -1;
    ageMs = 0;
    cJSON *root = cJSON_ParseWithOpts(body, nullptr, true);
    if (!root) return false;
    auto get = [root](const char *key) {return cJSON_GetObjectItemCaseSensitive(root, key);};
    auto state=get("state"), pct=get("level"), dist=get("distance"), depth=get("depth");
    // Legacy fast-sampling firmware omitted ageMs.
    auto age=get("ageMs");
    if ((!age || (cJSON_IsNumber(age) && age->valuedouble==age->valueint &&
                  age->valueint>=0 && age->valueint<10000)) &&
        cJSON_IsString(state) && !strcmp(state->valuestring,"Live") &&
        cJSON_IsNumber(pct) && pct->valuedouble==pct->valueint &&
        pct->valueint>=0 && pct->valueint<=100 &&
        cJSON_IsNumber(dist) && dist->valuedouble>=25 && dist->valuedouble<=600 &&
        cJSON_IsNumber(depth) && depth->valuedouble>=0 && depth->valuedouble<=600) {
      if (age) ageMs=age->valueint;
      level=pct->valueint;
      distanceMm=lround(dist->valuedouble*10);
      depthMm=lround(depth->valuedouble*10);
    }
    cJSON_Delete(root);
    return level>=0;
  }
};
