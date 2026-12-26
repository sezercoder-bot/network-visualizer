import assert from 'node:assert/strict'
import {spawnSync} from 'node:child_process'
import {test} from 'node:test'
import {fileURLToPath} from 'node:url'
import {analyze} from './bursts.mjs'

const head = 'second,protocol,bytes\n'
const cliPath = fileURLToPath(new URL('./bursts.mjs', import.meta.url))
const samplePath = fileURLToPath(new URL('./traffic.csv', import.meta.url))

test('peak window, missing seconds, and window cap', () => {
  const input = head + '4,TCP,60\n0,UDP,30\n0,TCP,30\n'
  const result = analyze(input, 2)
  assert.equal(result.missingSeconds, 3)
  assert.deepEqual(result.peak, {start: 0, end: 1, bytes: 60, protocols: {UDP: 30, TCP: 30}})
  assert.equal(analyze(input, 10).peak.bytes, 120)
})

test('normalizes protocol case and handles BOM and CRLF', () => {
  const input = '\uFEFFsecond,protocol,bytes\r\n0,tcp,10\r\n0,TCP,20\r\n2,udp,5\r\n'
  const result = analyze(input, 2)
  assert.deepEqual(result.protocols, {TCP: 30, UDP: 5})
  assert.deepEqual(result.peak, {start: 0, end: 1, bytes: 30, protocols: {TCP: 30}})
  assert.equal(result.missingSeconds, 1)
})

test('tie-breaking picks earliest window and zero-byte capture works', () => {
  const tied = head + '0,TCP,10\n2,TCP,10\n'
  assert.equal(analyze(tied, 1).peak.start, 0)
  const zeros = head + '5,ICMP,0\n'
  assert.deepEqual(analyze(zeros, 3), {
    total: 0,
    protocols: {ICMP: 0},
    missingSeconds: 0,
    peak: {start: 5, end: 5, bytes: 0, protocols: {ICMP: 0}},
  })
})

test('accepts boundary values and rejects corrupt rows and widths', () => {
  assert.equal(analyze(head + '86399,TCP,4294967296\n', 86400).total, 4294967296)
  for (const row of [
    '',
    '86400,A,0',
    '0,,3',
    '0,TCP,-2',
    '0,A,1,2',
    '0,TCP,4294967297',
    '0,ABCDEFGHIJKLMNOPQ,1',
    '0,TCP_1,1',
    '0,TCP-1,1',
    '0,T CP,1',
  ]) {
    assert.throws(() => analyze(head + row), `expected rejection for ${row}`)
  }
  assert.throws(() => analyze(''))
  assert.throws(() => analyze(head))
  for (const badWidth of [0, -1, 86401, 1.5, NaN, Infinity]) {
    assert.throws(() => analyze(head + '0,TCP,1\n', badWidth))
  }
})

test('CLI handles valid invocation and rejects invalid arguments', () => {
  const ok = spawnSync(process.execPath, [cliPath, samplePath, '3'], {encoding: 'utf8'})
  assert.equal(ok.status, 0)
  assert.equal(JSON.parse(ok.stdout).total, 6658)

  for (const args of [
    ['nonexistent-file.csv', '3'],
    [samplePath, '3.0'],
    [samplePath, '1e1'],
    [samplePath, '0x10'],
    [samplePath, '3', 'extra'],
  ]) {
    const res = spawnSync(process.execPath, [cliPath, ...args], {encoding: 'utf8'})
    assert.notEqual(res.status, 0, `expected failure for ${args.join(' ')}`)
  }
})
