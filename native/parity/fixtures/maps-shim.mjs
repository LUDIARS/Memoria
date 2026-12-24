// Node 版の Google の地図・HeartRails・LINE・天気・ブリーフィングの材料・運行情報の相手への要求を、偽の相手へ向ける (Node 版は宛先を変えられない)
const realFetch = globalThis.fetch;
const services = {
  'https://places.googleapis.com': process.env.MEMORIA_GOOGLE_PLACES_BASE, 'https://maps.googleapis.com': process.env.MEMORIA_GOOGLE_MAPS_BASE,
  'https://api.line.me': process.env.MEMORIA_LINE_API_BASE,
  'https://www.googleapis.com': process.env.MEMORIA_GOOGLE_GEOLOCATION_BASE, 'https://express.heartrails.com': process.env.MEMORIA_HEARTRAILS_BASE,
  'https://api.open-meteo.com': process.env.MEMORIA_OPEN_METEO_BASE, 'https://api.met.no': process.env.MEMORIA_METNO_BASE,
  'https://tetsudo.rti-giken.jp': process.env.MEMORIA_TRAIN_DELAY_BASE, 'https://air-quality-api.open-meteo.com': process.env.MEMORIA_AIR_QUALITY_BASE,
  'https://api.p2pquake.net': process.env.MEMORIA_P2PQUAKE_BASE, 'https://www.jma.go.jp': process.env.MEMORIA_JMA_BASE, 'https://transit.yahoo.co.jp': process.env.MEMORIA_YAHOO_TRANSIT_BASE,
  'https://api.openweathermap.org': process.env.MEMORIA_OPENWEATHERMAP_BASE, 'https://api.weatherapi.com': process.env.MEMORIA_WEATHERAPI_BASE,
};
globalThis.fetch = (url, init) => {
  const origin = typeof url === 'string' && Object.keys(services).find((known) => url.startsWith(known));
  return realFetch(origin ? url.replace(origin, services[origin]) : url, init);
};
