// 判断ルールの見直し (/api/blackbox)。育ち方は weather.mjs の growing で見る
import { refusedAs } from '../lib/compare.mjs';
import { makeRandom } from '../lib/samples.mjs';

const maskIds = (json) => json.replace(/[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}/g, '<uuid>');
const STATES = ['candidate', 'trial', 'auto', 'retired'];
const FEATURES = ['peakAgreement', 'peakPop', 'maxPrecipMm', 'sources', 'month', '場所', 'flag', 'dow', 'topPlace', 'topVisits', 'candidateCount'];

/** 決まった並びの乱数で作る条件。形の正しいものだけ */
export function condition(random, depth = 0) {
  const op = random.pick(depth > 3 ? ['cmp', 'in'] : ['cmp', 'cmp', 'in', 'and', 'or', 'not']);
  const value = () => random.pick([0, 1, 2, 5, 12, 0.6, 60, '学校', '1', '']);
  if (op === 'cmp') return { op, feature: random.pick(FEATURES), cmp: random.pick(['>', '>=', '<', '<=', '==', '!=']), value: random.pick([value(), true, false]) };
  if (op === 'in') return { op, feature: random.pick(FEATURES), values: Array.from({ length: 1 + random.int(3) }, value) };
  if (op === 'not') return { op, clause: condition(random, depth + 1) };
  return { op, clauses: Array.from({ length: 1 + random.int(3) }, () => condition(random, depth + 1)) };
}

export const fixRow = (table, row) => (table === 'blackbox_rules' ? { ...row, id: maskIds(row.id) } : row);

const [DECIDED, UNDECIDED] = [true, false].map((isDecided) => Array.from({ length: 120 }, (_, i) => i + 1).filter((id) => (id % 4 === 0) === isDecided));

export function seed(db) {
  const random = makeRandom(11);
  const rule = db.prepare(`INSERT INTO blackbox_rules (id, domain, description, when_json, output_json, confidence, state, source, approvals, rejections, shadow_agreements, shadow_conflicts, proposals, fingerprint, priority, created_at, updated_at)
    VALUES (?, ?, ?, ?, ?, ?, ?, 'llm', ?, ?, ?, ?, 1, ?, ?, ?, '2026-01-01T00:00:00.000Z')`);
  for (let i = 0; i < 40; i++) {
    rule.run(`rule-${i}`, random.pick(['weather.will_rain', 'weather.likely_place', 'ほか']), `説明 ${i}`, JSON.stringify(condition(random)), random.pick(['{"willRain":true}', '{"b":[1,{"z":1,"a":null}],"10":1,"2":3}', 'null', '']), random.pick([0, 0.7, 1]), STATES[i % 4],
      random.int(4), random.int(4), random.int(4), random.int(3), `f${i}`, random.pick([0, 0, 5, -1, 2.5]), `2026-01-0${1 + random.int(3)}T00:00:00.000Z`);
  }
  rule.run('odd', 'odd', '', '{"op":"xor"}', '', 0.5, 'trial', 0, 0, 0, 0, '', 0, '2026-01-01T00:00:00.000Z');
  const decision = db.prepare('INSERT INTO blackbox_decisions (domain, input_json, features_json, output_json, source, rule_id, confidence, rationale, status, verdict, shadow_json, created_at, reviewed_at) VALUES (?, ?, ?, ?, ?, ?, 0.5, ?, ?, ?, ?, ?, NULL)');
  for (let i = 0; i < 120; i++) {
    const isRule = random.int(2) === 1;
    const shadow = Array.from({ length: random.int(4) }, () => ({ ruleId: `rule-${random.int(45)}`, agreed: random.int(2) === 1 }));
    decision.run(random.pick(['weather.will_rain', 'ほか']), random.pick(['{"a":1}', null, '']), random.pick(['{"month":6}', null]), random.pick(['{"willRain":false}', null, 'null']), isRule ? 'rule' : 'llm', isRule ? random.pick([`rule-${random.int(40)}`, 'gone', null]) : null,
      `理由 ${i}`, random.pick(['pending_review', 'pending_review', 'auto']), DECIDED.includes(i + 1) ? 'ok' : null, random.pick([JSON.stringify(shadow), JSON.stringify(shadow), null]), `2026-01-02T00:00:${String(i % 60).padStart(2, '0')}.000Z`);
  }
}

const post = (path, body, note) => ({ method: 'POST', path: `/api/blackbox/${path}`, body, note, rewrite: maskIds });
const list = (query) => ({ path: `/api/blackbox/${query}`, rewrite: maskIds });
const random = makeRandom(12);
const add = (more) => post('rules', { domain: 'd', description: '手で', when: { op: 'cmp', feature: 'x', cmp: '==', value: 1 }, ...more });
const deep = (levels) => (levels === 0 ? { op: 'cmp', feature: 'x', cmp: '<', value: 0 } : { op: 'not', clause: deep(levels - 1) });
const badConditions = [
  undefined, null, 5, 'x', [], {}, { op: 5 }, { op: null }, { op: 'xor' }, { op: 'and' }, { op: 'and', clauses: [] }, { op: 'or', clauses: {} }, { op: 'and', clauses: [null] }, { op: 'not' }, { op: 'not', clause: { op: 'in' } }, { op: 'in', feature: 'a' }, { op: 'in', feature: 'a', values: [] },
  { op: 'in', feature: 'a', values: [1, true] }, { op: 'in', feature: 5, values: [1] }, { op: 'cmp', cmp: '>' }, { op: 'cmp', feature: 'a', cmp: '=' }, { op: 'cmp', feature: 'a', cmp: '>', value: null }, { op: 'cmp', feature: 'a', cmp: '>', value: [] }, deep(8), deep(9), deep(30),
];

export const requests = [
  list('rules'), ...['weather.will_rain', 'ほか', 'odd', '', 'x'].map((domain) => list(`rules?domain=${encodeURIComponent(domain)}`)), list('decisions'), ...['0', '1', '-3', 'x', '1000', '1.5'].map((limit) => list(`decisions?limit=${limit}`)), list('decisions?domain=%E3%81%BB%E3%81%8B&limit=5'),
  ...badConditions.map((when) => add({ when })), post('rules', '{'), post('rules', []), ...[{ domain: '' }, { domain: 5 }, { description: null }, { description: '' }, { output: { b: 1, a: [2, { d: 1, c: 0 }] } }, { output: 0 }, { confidence: 5, priority: 1.5 }, { confidence: '1', priority: null }, ...[...STATES, 'x', 5].map((state) => ({ state }))].map(add),
  add({ when: { extra: 1, value: 1.50, cmp: '==', feature: 'x', op: 'cmp' }, note: '項目の順と余分' }), ...Array.from({ length: 40 }, () => add({ when: condition(random), output: { willRain: true } })), list('rules?domain=d'),
  ...['trial', 'auto', 'retired', 'candidate', 'x', 5].map((state) => post('rules/rule-1/toggle', { state })), ...[true, false, 1].map((enabled) => post('rules/rule-2/toggle', { enabled })), post('rules/rule-3/toggle', { state: 'x', enabled: true }), post('rules/none/toggle', { state: 'auto' }), post('rules/rule-3/toggle', '{'),
  ...['x', '1.5', '0', '999'].map((id) => post(`decisions/${id}/verdict`, { verdict: 'ok' })), ...[{}, { verdict: 'OK' }, '{', { verdict: true }].map((body) => post('decisions/1/verdict', body)),
  // 判断は 1 度だけ数える。もう済んだものへの逆の判断は、C++ 版だけが断る (Node 版は、押すたびに数える)
  ...UNDECIDED.map((id) => post(`decisions/${id}/verdict`, { verdict: random.int(3) ? 'ng' : 'ok' })), ...DECIDED.slice(0, 3).map((id) => refusedAs(409, post(`decisions/${id}/verdict`, { verdict: 'ng' }))), list('rules'), list('decisions?limit=200'),
];
