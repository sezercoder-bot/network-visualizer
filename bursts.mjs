import {readFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'

export function analyze(csv, width = 3) {
  if (!Number.isInteger(width) || width < 1 || width > 86400)
    throw Error('Window must be 1–86400 seconds')
  const [header, ...rows] = csv.replace(/^\uFEFF/, '').trimEnd().split(/\r?\n/)
  if (header !== 'second,protocol,bytes' || !rows.length) throw Error('Expected traffic.csv format')
  const buckets = new Map()
  const totals = new Map()
  let total = 0
  for (const [i, row] of rows.entries()) {
    const match = /^(\d{1,5}),([A-Za-z0-9]{1,16}),(\d{1,10})$/.exec(row)
    if (!match || +match[1] >= 86400 || +match[3] > 2**32)
      throw Error('Invalid row ' + (i + 2))
    const t = +match[1], protocol = match[2].toUpperCase(), bytes = +match[3]
    if (!Number.isSafeInteger(total += bytes)) throw Error('Byte total too large')
    if (!buckets.has(t)) buckets.set(t, [])
    buckets.get(t).push([protocol, bytes])
    totals.set(protocol, (totals.get(protocol) ?? 0) + bytes)
  }
  const seconds = [...buckets.keys()].sort((a,b) => a-b)
  const last = seconds.at(-1)
  const window = Math.min(width, last - seconds[0] + 1)
  let peak = -1, start, running = 0
  const volume = t => (buckets.get(t) ?? []).reduce((n, pair) => n+pair[1], 0)
  for (let t = seconds[0]; t <= last; t++) {
    running += volume(t) - volume(t-window)
    if (t >= seconds[0]+window-1 && running > peak) {
      peak = running
      start = t-window+1
    }
  }
  const mix = new Map()
  for (let t = start; t < start+window; t++)
    for (const [key,n] of buckets.get(t) ?? []) mix.set(key,(mix.get(key) ?? 0)+n)
  const rank = m => Object.fromEntries([...m].sort((a,b) => b[1]-a[1]))
  return {total, protocols: rank(totals), missingSeconds: last-seconds[0]+1-seconds.length,
    peak: {start, end: start+window-1, bytes: peak, protocols: rank(mix)}}
}
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  try {
    if (process.argv.length > 4) throw Error('Too many arguments')
    const rawWidth = process.argv[3]
    if (rawWidth !== undefined && !/^\d+$/.test(rawWidth))
      throw Error('Window must be 1–86400 seconds')
    const width = rawWidth === undefined ? 3 : Number(rawWidth)
    console.log(JSON.stringify(analyze(readFileSync(process.argv[2] ?? 'traffic.csv','utf8'),
      width), null, 2))
  } catch (e) { console.error(e.message); process.exitCode = 1 }
}
