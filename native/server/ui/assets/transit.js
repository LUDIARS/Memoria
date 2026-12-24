// 交通: 打った文字に合う駅を候補に出す。経路は、押した時に Google Maps を別の窓で開く
import { enhance } from './ui.js';

const TYPING_MS = 300;
const SHOWN = 20;
const METERS_PER_KM = 1000;

const distanceText = (meters) => (meters < METERS_PER_KM ? `${Math.round(meters)}m` : `${(meters / METERS_PER_KM).toFixed(1)}km`);

function stationOption({ name, prefecture, lines, distance_m: distance }) {
  const line = lines.length > 1 ? `${lines[0]} ほか ${lines.length - 1} 路線` : lines[0];
  const option = document.createElement('option');
  option.value = name;
  option.label = [name, prefecture, line, distance != null && distanceText(distance)].filter(Boolean).join(' · ');
  return option;
}

enhance('[data-stations]', (input) => {
  let timer = null;
  let asked = '';
  const suggest = async () => {
    const response = await fetch(`/api/transit/stations/local?${new URLSearchParams({ q: asked, limit: SHOWN })}`).catch(() => null);		// 候補が出ないだけで、そのまま打てる
    if (!response?.ok) return;
    const { items } = await response.json();
    if (input.value.trim() === asked) input.list.replaceChildren(...items.map(stationOption));
  };
  input.addEventListener('input', () => {
    clearTimeout(timer);
    const text = input.value.trim();
    if (text === '' || text === asked || [...input.list.options].some((option) => option.value === text)) return;
    asked = text;
    timer = setTimeout(suggest, TYPING_MS);
  });
});

enhance('form[data-route]', (form) => {
  form.addEventListener('submit', () => {
    const route = new URLSearchParams({ api: 1, origin: form.elements.from.value, destination: form.elements.to.value, travelmode: 'transit' });
    window.open(`https://www.google.com/maps/dir/?${route}`, '_blank', 'noopener');
  });
});
