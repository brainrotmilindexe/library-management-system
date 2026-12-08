/*
 * Worker for the published static build.  The interface is a hash-routed
 * single page, so every request is a plain asset lookup.
 */
export default {
  async fetch(request, env) {
    return env.ASSETS.fetch(request);
  }
};
