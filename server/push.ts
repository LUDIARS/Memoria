/**
 * WebPush 配信 — Memoria 内蔵。 Nuntius と独立したシングルユーザ向け実装。
 *
 * VAPID 鍵は env が無ければ起動時に generate し、`<dataDir>/vapid.json`
 * に永続化する (鍵を毎回再生成すると既存購読が無効になる)。
 *
 * 既存購読は `push_subscriptions` テーブルで管理。 410/404 を受けた
 * subscription は revokedAt を立てて以降の送信対象から外す。
 */

import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import path from 'node:path';
import type BetterSqlite3 from 'better-sqlite3';
import webpush from 'web-push';
import {
  insertPushSubscription,
  listActivePushSubscriptions,
  markPushSubscriptionRevoked,
  findPushSubscriptionByEndpoint,
} from './db.js';
import type { PushSubscriptionRow } from './db/types/push.js';

type Db = BetterSqlite3.Database;

export interface PushPayload {
  title?: string;
  body?: string;
  url?: string;
  tag?: string;
  [key: string]: unknown;
}

export interface PushSendResult {
  sent: number;
  revoked: number;
  errors: { id?: number; status?: number; message: string }[];
}

let configured = false;
let publicKey = '';
let privateKey = '';
const subject = process.env.VAPID_SUBJECT || 'mailto:noreply@memoria.local';

/** 起動時に env or data/vapid.json から VAPID 鍵を読み込み、 web-push を構成 */
export function initWebPush(dataDir: string): void {
  if (process.env.VAPID_PUBLIC_KEY && process.env.VAPID_PRIVATE_KEY) {
    publicKey = process.env.VAPID_PUBLIC_KEY;
    privateKey = process.env.VAPID_PRIVATE_KEY;
  } else {
    const file = path.join(dataDir, 'vapid.json');
    if (existsSync(file)) {
      const j = JSON.parse(readFileSync(file, 'utf8')) as { publicKey: string; privateKey: string };
      publicKey = j.publicKey;
      privateKey = j.privateKey;
    } else {
      const keys = webpush.generateVAPIDKeys();
      publicKey = keys.publicKey;
      privateKey = keys.privateKey;
      writeFileSync(file, JSON.stringify({ publicKey, privateKey }, null, 2));
      console.log(`[push] generated VAPID keys at ${file}`);
    }
  }
  webpush.setVapidDetails(subject, publicKey, privateKey);
  configured = true;
}

export function getVapidPublicKey(): string {
  return configured ? publicKey : '';
}

interface SaveSubscriptionInput {
  endpoint: string;
  p256dh: string;
  auth: string;
  label?: string | null;
  userAgent?: string | null;
}

/**
 * PushManager.subscribe() の結果を保存。 同一 endpoint があれば再有効化
 * (revokedAt を null に戻す)。 戻り値は保存後の row id。
 */
export function saveSubscription(
  db: Db,
  { endpoint, p256dh, auth, label, userAgent }: SaveSubscriptionInput,
): number {
  if (!endpoint || !p256dh || !auth) {
    throw new Error('endpoint, p256dh, auth are required');
  }
  const existing = findPushSubscriptionByEndpoint(db, endpoint) as PushSubscriptionRow | undefined;
  if (existing) {
    return insertPushSubscription(db, {
      id: existing.id,
      endpoint,
      p256dh,
      auth,
      label: label ?? existing.label ?? null,
      userAgent: userAgent ?? existing.user_agent ?? null,
      revokedAt: null,
    });
  }
  return insertPushSubscription(db, {
    id: undefined,
    endpoint,
    p256dh,
    auth,
    label: label ?? null,
    userAgent: userAgent ?? null,
    revokedAt: undefined,
  });
}

/** 知らせを頼む側 (Actio) は 10 秒で諦めて出し直すので、それより先に答える。 */
const SEND_TIMEOUT_MS = 8_000;

/**
 * 全アクティブ subscription に並べて payload を送る。 410/404 は revoke 扱い。
 * 戻り値: { sent, revoked, errors }。 通知失敗で main flow を止めない。
 */
export async function sendPushToAll(
  db: Db,
  payload: PushPayload,
): Promise<PushSendResult> {
  if (!configured) {
    return { sent: 0, revoked: 0, errors: [{ message: 'VAPID not configured' }] };
  }
  const subs = listActivePushSubscriptions(db) as PushSubscriptionRow[];
  let sent = 0;
  let revoked = 0;
  const errors: PushSendResult['errors'] = [];
  const json = JSON.stringify(payload ?? {});

  // 1 台が答えなくても、ほかの端末を待たせない。結果は購読の順にまとめる
  const outcomes = await Promise.allSettled(subs.map(async s => webpush.sendNotification(
    { endpoint: s.endpoint, keys: { p256dh: s.p256dh, auth: s.auth } },
    json,
    { timeout: SEND_TIMEOUT_MS },
  )));
  for (const [index, outcome] of outcomes.entries()) {
    const s = subs[index];
    if (outcome.status === 'fulfilled') {
      sent += 1;
    } else {
      const err: unknown = outcome.reason;
      const status = err && typeof err === 'object' && 'statusCode' in err
        ? Number((err as { statusCode: unknown }).statusCode)
        : 0;
      if (status === 404 || status === 410) {
        markPushSubscriptionRevoked(db, s.id);
        revoked += 1;
      } else {
        errors.push({
          id: s.id,
          status,
          message: err instanceof Error ? err.message : String(err),
        });
      }
    }
  }
  return { sent, revoked, errors };
}
