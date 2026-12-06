export const VERSION = 'epub-prefix-v4';
export const LIMITS = Object.freeze({body: 16384, chapters: 128});
const encoder = new TextEncoder();
export const bytes = value => encoder.encode(value).length;
export function reply(data, status = 200, extra = {}) {
  return new Response(JSON.stringify(data), {status, headers: {'content-type': 'application/json; charset=utf-8', 'cache-control': 'no-store', ...extra}});
}
export async function readBounded(response, maximum = LIMITS.body) {
  if (Number(response.headers.get('content-length')) > maximum) throw new Error('too_large');
  if (!response.body) return '';
  const reader = response.body.getReader();
  const decoder = new TextDecoder('utf-8', {fatal: true});
  let size = 0, text = '';
  try {
    for (;;) {
      const {done, value} = await reader.read();
      if (done) break;
      size += value.byteLength;
      if (size > maximum) throw new Error('too_large');
      text += decoder.decode(value, {stream: true});
    }
    return text + decoder.decode();
  } finally { await reader.cancel().catch(() => {}); reader.releaseLock(); }
}
const bounded = (s, max) => typeof s === 'string' && s.trim().length > 0 && bytes(s) <= max;
export function validate(value) {
  if (![2, 3].includes(value?.protocol) || !(value.protocol === 3 ? /^[a-f0-9]{64}$/ : /^[a-f0-9]{16}$/).test(value.bookKey || '') ||
      !Number.isInteger(value.cutoff?.spine) || value.cutoff.spine <= 0 || value.cutoff.spine > 4096 ||
      !bounded(value.cutoff?.href, 1024) || !bounded(value.throughTitle, 160) ||
      !Number.isInteger(value.summarizeThroughChapter) || value.summarizeThroughChapter < 0 || value.summarizeThroughChapter > 4096)
    throw new Error('invalid_boundary');
  if (value.regenerateId !== undefined && !/^[a-f0-9]{16,32}$/.test(value.regenerateId))
    throw new Error('invalid_refresh');
  return {protocol: value.protocol, bookKey: value.bookKey, cutoff: {spine: value.cutoff.spine, href: value.cutoff.href},
    throughTitle: value.throughTitle, summarizeThroughChapter: value.summarizeThroughChapter,
    ...(value.regenerateId ? {regenerateId: value.regenerateId} : {})};
}
export async function digest(value) {
  return [...new Uint8Array(await crypto.subtle.digest('SHA-256', encoder.encode(value)))].map(b => b.toString(16).padStart(2, '0')).join('');
}
export async function keyFor(value, model) { return digest(JSON.stringify([VERSION, model, value])); }

// Alarms replace the previous alarm. Preserve an earlier cleanup even while
// new readers keep making plans; the transaction also covers alarm races.
export async function scheduleCleanup(storage, at) {
  await storage.transaction(async tx => {
    const previous = await tx.getAlarm();
    if (previous === null || previous > at) await tx.setAlarm(at);
  });
}

export function recapLengthValid(summary, language = 'und', minimumWords = 30) {
  if (bytes(summary) > 4096 || !summary.trim()) return false;
  // Whitespace is not a word boundary in Japanese/Chinese/Thai. ICU's word
  // segmentation uses the response language without adding model calls.
  let segmenter;
  try { segmenter = new Intl.Segmenter(language || 'und', {granularity: 'word'}); }
  catch { segmenter = new Intl.Segmenter('und', {granularity: 'word'}); }
  let words = 0;
  for (const segment of segmenter.segment(summary)) if (segment.isWordLike) ++words;
  return words >= minimumWords && words <= 250;
}
