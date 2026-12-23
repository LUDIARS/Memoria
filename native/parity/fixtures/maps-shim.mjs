// Node 版の Google の地図・HeartRails・LINE への要求を、偽の相手へ向ける (Node 版は宛先を変えられない)
const realFetch = globalThis.fetch;
const services = {
  'https://places.googleapis.com': process.env.MEMORIA_GOOGLE_PLACES_BASE, 'https://maps.googleapis.com': process.env.MEMORIA_GOOGLE_MAPS_BASE,
  'https://api.line.me': process.env.MEMORIA_LINE_API_BASE,
  'https://www.googleapis.com': process.env.MEMORIA_GOOGLE_GEOLOCATION_BASE, 'https://express.heartrails.com': process.env.MEMORIA_HEARTRAILS_BASE,
};
globalThis.fetch = (url, init) => {
  const origin = typeof url === 'string' && Object.keys(services).find((known) => url.startsWith(known));
  return realFetch(origin ? url.replace(origin, services[origin]) : url, init);
};
