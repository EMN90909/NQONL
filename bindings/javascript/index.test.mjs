import {test} from 'node:test';import assert from 'node:assert/strict';import {records} from './index.mjs';
test('exact lexemes',async()=>{const got=[];for await(const line of records('binding-fixture.nqonl'))got.push(line);assert.deepEqual(got,['{"id":18446744073709551615,"text":"true"}']);});
