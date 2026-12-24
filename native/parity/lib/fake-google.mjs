// 偽の google.maps。描いたもの・動かした先を覚えるだけで、Google へはつながない
export function fakeGoogle() {
  const seen = { maps: [], markers: [], lines: [], searches: [], status: 'OK', results: [] };
  const latLng = ({ lat, lng }) => ({ lat: () => lat, lng: () => lng });
  class Thing {
    constructor() { this.listeners = {}; }
    addListener(name, run) { this.listeners[name] = run; }
    fire(name, spot) { this.listeners[name]({ latLng: latLng(spot) }); }
  }
  class GoogleMap extends Thing {
    constructor(element, options) {
      super();
      Object.assign(this, { element, center: options.center, zoom: options.zoom, fitted: null });
      element.textContent = '地図';
      seen.maps.push(this);
    }
    setCenter(spot) { this.center = spot; }
    getCenter() { return this.center; }
    panTo(spot) { this.center = spot; }
    setZoom(zoom) { this.zoom = zoom; }
    getZoom() { return this.zoom; }
    fitBounds(bounds) { this.fitted = bounds.spots; }
  }
  class Marker extends Thing {
    constructor(options) { super(); Object.assign(this, options); seen.markers.push(this); }
    setMap(map) { this.map = map; }
    setPosition(spot) { this.position = spot; }
    setTitle(title) { this.title = title; }
  }
  class Polyline {
    constructor(options) { Object.assign(this, options); seen.lines.push(this); }
    setMap(map) { this.map = map; }
  }
  class LatLngBounds {
    spots = [];
    extend(spot) { this.spots.push(spot); }
  }
  class PlacesService {
    textSearch(request, done) { this.#answer(request, done); }
    nearbySearch(request, done) { this.#answer(request, done); }
    #answer(request, done) {
      seen.searches.push(request);
      done(seen.results.map((found) => ({ ...found, geometry: { location: latLng(found) } })), seen.status);
    }
  }
  const maps = { Map: GoogleMap, Marker, Polyline, LatLngBounds, SymbolPath: { CIRCLE: 0 }, places: { PlacesService, PlacesServiceStatus: { OK: 'OK', ZERO_RESULTS: 'ZERO_RESULTS' }, RankBy: { DISTANCE: 1 } } };
  const shown = (list) => list.filter((one) => one.map);
  return { maps, seen, markers: () => shown(seen.markers), lines: () => shown(seen.lines), pins: () => shown(seen.markers).filter((marker) => marker.draggable), dots: () => shown(seen.markers).filter((marker) => marker.zIndex === 5) };
}
