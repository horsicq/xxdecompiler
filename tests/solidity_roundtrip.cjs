/* Optional validation tools are isolated in the build directory. */
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');
const { execFileSync } = require('node:child_process');
const [generator, outputDir, toolDir] = process.argv.slice(2);
if (!generator || !outputDir || !toolDir) throw new Error('generator, output directory and npm tool directory required');
const load = createRequire(path.resolve(toolDir, 'validation.cjs'));
const solc = load('solc');
const { createEVM } = load('@ethereumjs/evm');
const { Common, Mainnet, Hardfork } = load('@ethereumjs/common');
fs.mkdirSync(outputDir, { recursive: true });
const sourcePath = path.join(outputDir, 'Generated.sol');
execFileSync(generator, ['--emit-solidity', sourcePath], { timeout: 30000 });
const input = { language: 'Solidity', sources: {'Generated.sol': { content: fs.readFileSync(sourcePath, 'utf8') }},
  settings: { optimizer: {enabled:true,runs:200}, evmVersion:'prague',
    outputSelection: {'*': {'*': ['evm.deployedBytecode.object']}} } };
const compiled = JSON.parse(solc.compile(JSON.stringify(input)));
const errors = (compiled.errors || []).filter(e => e.severity === 'error');
if (errors.length) throw new Error(errors.map(e => e.formattedMessage).join('\n'));
const code = compiled.contracts['Generated.sol'].Generated.evm.deployedBytecode.object;
fs.writeFileSync(path.join(outputDir,'compiled.hex'), code);
(async () => {
  const common = new Common({chain:Mainnet,hardfork:Hardfork.Prague});
  const evm = await createEVM({common});
  const original = await evm.runCode({code:Buffer.from('60026007035f5260205ff3','hex'),gasLimit:1000000n});
  const rebuilt = await evm.runCode({code:Buffer.from(code,'hex'),gasLimit:1000000n});
  if (original.exceptionError || rebuilt.exceptionError) throw new Error(String(original.exceptionError || rebuilt.exceptionError));
  if (!Buffer.from(original.returnValue).equals(Buffer.from(rebuilt.returnValue))) throw new Error('EVM return data differs after Solidity compilation');
  if (BigInt('0x'+Buffer.from(rebuilt.returnValue).toString('hex')) !== 5n) throw new Error('unexpected EVM subtraction result');
  console.log('Solidity/EVM round-trip passed with solc '+solc.version());
})().catch(error => {console.error(error);process.exitCode=1;});
