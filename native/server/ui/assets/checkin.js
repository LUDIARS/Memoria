// 開いている間、5 分ごとに現在地を送り、登録した作業場所にいるかを確かめる。
// 位置情報をもう許してあるときだけ動く (勝手に許可を求めない)。設定で切ってあれば、このファイルを読み込まない
const EVERY_MS = 5 * 60_000;
const LOOK_MS = 30_000;
const LAST_KEY = 'memoria.checkin.at';		// ほかの窓や、次に開いた画面とも間をそろえる

async function checkIn() {
  if (document.hidden || !navigator.geolocation || !navigator.permissions) return;
  if (Date.now() - Number(localStorage.getItem(LAST_KEY) ?? 0) < EVERY_MS) return;
  const { state } = await navigator.permissions.query({ name: 'geolocation' });
  if (state !== 'granted') return;
  localStorage.setItem(LAST_KEY, String(Date.now()));
  navigator.geolocation.getCurrentPosition(({ coords }) => {
    fetch('/api/work-locations/checkin', {
      method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ latitude: coords.latitude, longitude: coords.longitude }),
    }).catch(() => {});		// 次の回でまた試す
  }, () => {}, { enableHighAccuracy: false, timeout: 8000, maximumAge: EVERY_MS });
}

setInterval(checkIn, LOOK_MS);
document.addEventListener('visibilitychange', checkIn);
checkIn();
