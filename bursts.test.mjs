import assert from 'node:assert/strict'
import {analyze} from './bursts.mjs'
const head = 'second,protocol,bytes\n'
const input = head+'4,TCP,60\n0,UDP,30\n0,TCP,30\n'
const result = analyze(input,2)
assert.equal(result.missingSeconds,3)
assert.deepEqual(result.peak,{start:0,end:1,bytes:60,protocols:{UDP:30,TCP:30}})
assert.equal(analyze(input,10).peak.bytes,120)
for (const row of ['','86400,A,0','0,,3','0,TCP,-2','0,A,1,2'])
  assert.throws(() => analyze(head+row))
assert.throws(() => analyze(input,0))
