// Open-Meteo・MET Norway・OpenWeatherMap・WeatherAPI の代わり。どちらの本体からも、同じ要求が 1 回ずつ届くはず
import { once } from 'node:events';
import { createServer } from 'node:http';

const BASES = { MEMORIA_OPEN_METEO_BASE: 'open-meteo', MEMORIA_METNO_BASE: 'metno', MEMORIA_OPENWEATHERMAP_BASE: 'openweathermap', MEMORIA_WEATHERAPI_BASE: 'weatherapi' };

/** answer({ provider, path, query, lat, lon }) は、JSON にする値か { status, text } */
export async function startWeather(answer) {
  const received = [];
  const server = createServer((req, res) => {
    const url = new URL(req.url, 'http://weather.test');
    const [, provider, ...rest] = url.pathname.split('/');
    // 名乗りを決めているのは MET Norway への要求だけ
    received.push(JSON.stringify([req.method, req.url, provider === 'metno' ? req.headers['user-agent'] : null]));
    const [lat, lon] = (url.searchParams.get('q') ?? `${url.searchParams.get('latitude') ?? url.searchParams.get('lat')},${url.searchParams.get('longitude') ?? url.searchParams.get('lon')}`).split(',').map(Number);
    const reply = answer({ provider, path: `/${rest.join('/')}`, query: url.searchParams, lat, lon });
    const { status = 200, text = JSON.stringify(reply) } = reply?.text === undefined ? {} : reply;
    res.writeHead(status, { 'content-type': 'application/json' });
    res.end(text);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const base = `http://127.0.0.1:${server.address().port}`;
  return {
    env: Object.fromEntries(Object.entries(BASES).map(([name, path]) => [name, `${base}/${path}`])),
    check: () => [...new Set(received)].map((key) => [key, received.filter((other) => other === key).length]).filter(([, count]) => count % 2 !== 0).map(([key, count]) => `${key} が ${count} 回`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}
