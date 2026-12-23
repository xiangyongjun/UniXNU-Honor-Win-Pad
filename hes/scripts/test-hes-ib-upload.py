"""Exercise the built driver's Rust upload paths with a mock BO, without touching hardware."""
from pathlib import Path
import json, os, shutil, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
src=root/'NativeMetal'
stamp=json.loads((root/'private/gpu/metal-work/rust-source-stamp.json').read_text())
assert Path(stamp['source'])==src
assert subprocess.check_output(['git','-C',src,'rev-parse','HEAD'],text=True).strip()==stamp['driver_rev']
test=r'''
    #[test]
    fn hes_ib1_exact_upload() {
        for ring in [true,false] {
            let mut tr = MockXnuTransport::default();
            tr.params_flags |= params_flags::STATUS_PAGE | params_flags::SUBMIT_MANIFEST;
            tr.auto_retire_status_page = false;
            let mut backend = XnuAdrenoBackend::new(tr,1).unwrap();
            backend.set_pm4_ring_enabled(ring);
            // Synthetic CPU bytes only. No PM4 execution or access to live GPU memory.
            let words: Vec<u32> = (0..0x337u32).map(|k| 0xabcd0000 | k).collect();
            let f=backend.submit_ib_segments_with_manifest(
                &[IbSubmitSegment{ib1_words:&words,ib2_words:&[],ib2_patches:&[]}],
                &[],None,5_000_000_000).unwrap();
            assert!(f.value>0);
            assert_eq!(backend.pm4_ring_active(),ring);
            let b=backend.transport().last_submitted_buffers[0];
            assert_eq!(b.bytes,0x337*4);
            let data=backend.transport().bo_bytes(b.handle).unwrap();
            let offset=if ring { (b.iova-backend.pm4_ring.as_ref().unwrap().iova) as usize } else { 0 };
            for (i,w) in words.iter().enumerate() {
                let start=offset+4*i;
                assert_eq!(&data[start..start+4],&w.to_le_bytes());
            }
            println!("ring={ring} submitted and verified all 823 words (3292 bytes)");
        }
    }
'''
with tempfile.TemporaryDirectory() as td:
    work=Path(td)
    for part in ['rust','schema']:
        shutil.copytree(src/part,work/part,ignore=shutil.ignore_patterns('target','.git'))
    for part in ['Cargo.lock','Cargo.toml']:
        shutil.copy(src/part,work/part)
    p=work/'rust/backend-xnu-adreno/src/lib.rs'
    anchor='    #[test]\n    fn nm04a_pm4_ring_arena_wrap_rollback_status_retire_and_fault_purge()'
    s=p.read_text()
    assert s.count(anchor)==1
    p.write_text(s.replace(anchor,test+anchor))
    env=dict(os.environ,PATH=str(Path.home()/'.cargo/bin')+os.pathsep+os.environ['PATH'],CARGO_TARGET_DIR=str(work/'target'))
    subprocess.run(['cargo','test','--offline','--locked','-p','backend-xnu-adreno','--lib','--','--nocapture'],cwd=work,env=env,check=True)
