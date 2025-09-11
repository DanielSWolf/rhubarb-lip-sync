import { ExternalCli, device, throwError } from './util';
import { glob } from 'glob';
import { execa } from 'execa';
import { repoDir } from './repo-dir';
import { readFileSync, statSync } from 'fs';
import { join as joinPaths, relative, resolve, sep } from 'path';

const customDependencies = JSON.parse(readFileSync(joinPaths(repoDir, 'package.json'), 'utf8'))
  .customDependencies as Record<string, string>;

type Action = 'check' | 'fix';
type FileReporter = (file: string) => void;
/** Reports each unformatted file in check mode or each changed file in fix mode. */
type Formatter = (action: Action, report: FileReporter) => Promise<void>;

const allFormatters: readonly Formatter[] = [runClangFormat, runPrettier, runGersemi];
const executableSuffix = device.operatingSystem === 'windows' ? '.exe' : '';

/** Prints unformatted file paths and, if any are found, throws with the count and fix command. */
export async function checkCodeFormatting(): Promise<void> {
  const count = await runFormatters('check');
  if (count > 0) {
    throw new Error(
      `${count} ${count === 1 ? 'file is' : 'files are'} not properly formatted. ` +
        `Run \`npm run fix\` to fix ${count === 1 ? 'it' : 'them'}.`,
    );
  }
}

/** Formats code in place and prints the changed file paths and total count. */
export async function fixCodeFormatting(): Promise<void> {
  const count = await runFormatters('fix');
  console.log(`Formatted ${count} ${count === 1 ? 'file' : 'files'}.`);
}

/** Prints repo-relative paths and returns the number of unformatted or changed files. */
async function runFormatters(action: Action): Promise<number> {
  let count = 0;
  const report: FileReporter = (file: string): void => {
    const path = relative(repoDir, resolve(repoDir, file)).split(sep).join('/');
    console.log(action === 'check' ? `File requires formatting: ${path}` : `Formatted ${path}`);
    count++;
  };
  await Promise.all(allFormatters.map((runner): Promise<void> => runner(action, report)));
  return count;
}

function warnUnexpectedOutput(formatter: string, line: string): void {
  console.warn(`Warning: unexpected ${formatter} output: ${line}`);
}

/** Runs ClangFormat, a C/C++/... code formatter. */
async function runClangFormat(action: Action, report: FileReporter): Promise<void> {
  const files = await glob('rhubarb/{src,tests}/**/*.{c,h,cpp,hpp}', { cwd: repoDir, nodir: true });
  if (files.length === 0) return;

  const executable = `clang-format${executableSuffix}`;
  const changed: string[] = [];
  let context: 'source' | 'caret' | undefined;
  // Without --Werror, formatting violations don't hide actual command failures.
  await clangFormat.run(
    executable,
    ['--dry-run', '--ferror-limit=1', '--fno-color-diagnostics', ...files],
    {
      cwd: repoDir,
      stdio: [
        'ignore',
        'inherit',
        function* (chunk: unknown): Generator<never, void, unknown> {
          const line = String(chunk);
          // Each match is followed by a source line and, for ASCII source, a caret.
          if (context === 'source') {
            context = 'caret';
            return;
          }
          if (context === 'caret') {
            context = undefined;
            if (/^\s*\^$/.test(line)) return;
          }

          const match = /^(.+):\d+:\d+: warning: .* \[-Wclang-format-violations\]$/.exec(line);
          if (match) {
            const [, file] = match;
            context = 'source';
            if (action === 'check') report(file);
            else changed.push(file);
          } else {
            warnUnexpectedOutput('ClangFormat', line);
          }
        },
      ],
    },
  );

  for (const file of changed) {
    await clangFormat.run(executable, ['-i', '--Werror', file], { cwd: repoDir });
    report(file);
  }
}

/** Runs Prettier, a JavaScript/TypeScript/... code formatter. */
async function runPrettier(action: Action, report: FileReporter): Promise<void> {
  const result = await execa(
    'node',
    [
      'node_modules/prettier/bin/prettier.cjs',
      '--list-different',
      '--no-color',
      ...(action === 'fix' ? ['--write'] : []),
      '.',
    ],
    {
      cwd: repoDir,
      stderr: 'inherit',
      stdout: function* (chunk: unknown): Generator<never, void, unknown> {
        const line = String(chunk);
        let isFile = false;
        try {
          isFile = statSync(resolve(repoDir, line), { throwIfNoEntry: false })?.isFile() ?? false;
        } catch {
          // Unexpected output may not even be a valid path.
        }
        if (isFile) {
          report(line);
        } else {
          warnUnexpectedOutput('Prettier', line);
        }
      },
      reject: false,
    },
  );
  if (result.failed && (action !== 'check' || result.exitCode !== 1)) throw result;
}

/** Runs gersemi, a CMake code formatter. */
async function runGersemi(action: Action, report: FileReporter): Promise<void> {
  const files = await glob('{,rhubarb/,extras/**/}{CMakeLists.txt,*.cmake}', {
    cwd: repoDir,
    nodir: true,
  });
  if (files.length === 0) return;

  const executable = `uvx${executableSuffix}`;
  const gersemi = `gersemi@${customDependencies.gersemi}`;
  const changed: string[] = [];
  const result = await uv.run(executable, [gersemi, '--check', ...files], {
    cwd: repoDir,
    stdio: [
      'ignore',
      'inherit',
      function* (chunk: unknown): Generator<never, void, unknown> {
        const line = String(chunk);
        const match = /^(.+) would be reformatted$/.exec(line);
        if (match) {
          const [, file] = match;
          changed.push(file);
          if (action === 'check') report(file);
        } else {
          warnUnexpectedOutput('Gersemi', line);
        }
      },
    ],
    reject: false,
  });
  if (result.failed && (result.exitCode !== 1 || changed.length === 0)) throw result;
  if (action === 'check') return;

  for (const file of changed) {
    await uv.run(executable, [gersemi, '--in-place', file], { cwd: repoDir });
    report(file);
  }
}

const clangFormat = new ExternalCli({
  prettyName: 'ClangFormat',
  identifier: 'clang-format',
  version: customDependencies.clangFormat,
  getDownloadUrl: (version: string): string => {
    const [clangVersion, release] = version.split('@');
    const basename =
      {
        'windows-amd64': `clang-format-${clangVersion}_windows-amd64.exe`,
        'windows-arm64': null,
        'macos-amd64': `clang-format-${clangVersion}_macosx-amd64`,
        'macos-arm64': `clang-format-${clangVersion}_macos-arm-arm64`,
        'linux-amd64': `clang-format-${clangVersion}_linux-amd64`,
        'linux-arm64': null,
      }[device.platform] ??
      throwError(`No clang-format binary found for platform ${device.platform}.`);
    const releasesUrl = 'https://github.com/muttleyxd/clang-tools-static-binaries/releases';
    return `${releasesUrl}/download/${release}/${basename}`;
  },
  archiveKind: 'uncompressed',
});

const uv = new ExternalCli({
  prettyName: 'uv Python package manager',
  identifier: 'uv',
  version: customDependencies.uv,
  getDownloadUrl: (version: string): string => {
    const basename = {
      'windows-amd64': 'uv-x86_64-pc-windows-msvc.zip',
      'windows-arm64': 'uv-aarch64-pc-windows-msvc.zip',
      'macos-amd64': 'uv-x86_64-apple-darwin.tar.gz',
      'macos-arm64': 'uv-aarch64-apple-darwin.tar.gz',
      'linux-amd64': 'uv-x86_64-unknown-linux-gnu.tar.gz',
      'linux-arm64': 'uv-aarch64-unknown-linux-gnu.tar.gz',
    }[device.platform];
    const releasesUrl = 'https://github.com/astral-sh/uv/releases';
    return `${releasesUrl}/download/${version}/${basename}`;
  },
});
