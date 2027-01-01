// contract: "The Load operation can be used on a UAV" of R32G32B32A32_FLOAT (typed UAV load), and a typed store
// writes all components of the texel (Direct3D 11.3 functional specification 22.14.5, store_uav_typed: "writes 4
// component *32bit data"). so a shader that reads a texel, sets one component to a constant and stores the whole value
// leaves that constant's bits in that component of every texel it covers, whatever was there before: another value, a
// NaN, or the zero of the other sign (-0 == 0, but its bits differ), and the other components as they were.
// The Witcher 3 marks the light probes a pixel needs this way, where most are marked already. airconv leaves out the
// writes that change nothing (SkipUnchangedTextureWrites), and only those: one that stores another texture's value is
// written though the value has the constant already.
#include "d3d12_test.hpp"

static const char shader[] = R"(
RWTexture2D<float4> target : register(u0);
RWTexture2D<float4> source : register(u1);
[numthreads(8, 8, 1)] void mark(uint2 at : SV_DispatchThreadID) {
  for (uint i = 0; i < 4; i++) {
    uint2 to = (at / 2 * 2 + uint2(i & 1, i >> 1)) % 16;
    float4 texel = FROM[to];
    texel.y = MARK;
    target[to] = texel;
  }
}
)";

// what a texel of a texture holds before; the component that is set is given
static void
value(UINT texel[4], UINT x, UINT y, UINT set) {
  const UINT bits[4] = {0x3f000000 + x * 257 + y * 65539, set, 0xc0000000 + x, 0x7f7fffff};
  memcpy(texel, bits, sizeof(bits));
}

int
main(int argc, char **argv) {
  Compiler compiler;
  if (!front_end(argc, argv, compiler))
    return 77;
  ComPtr<ID3D12Device> device;
  CHECK(make_device(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)));
  D3D12_FEATURE_DATA_D3D12_OPTIONS options{};
  CHECK(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, sizeof(options)));
  if (!options.TypedUAVLoadAdditionalFormats) {
    printf("SKIP: no typed UAV loads\n");
    return 77;
  }
  ComPtr<ID3D12CommandQueue> queue;
  const D3D12_COMMAND_QUEUE_DESC queue_desc{D3D12_COMMAND_LIST_TYPE_DIRECT};
  CHECK(device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&queue)));
  ComPtr<ID3D12CommandAllocator> allocator;
  CHECK(device->CreateCommandAllocator(queue_desc.Type, IID_PPV_ARGS(&allocator)));
  ComPtr<ID3D12GraphicsCommandList> list;
  CHECK(device->CreateCommandList(0, queue_desc.Type, allocator.Get(), nullptr, IID_PPV_ARGS(&list)));
  CHECK(list->Close());
  ComPtr<ID3D12DescriptorHeap> heap;
  D3D12_DESCRIPTOR_HEAP_DESC heap_desc{
      D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 2, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
  };
  CHECK(device->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&heap)));
  D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 0};
  D3D12_ROOT_PARAMETER parameter{D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE};
  parameter.DescriptorTable = {1, &range};
  auto root = root_signature(device.Get(), {1, &parameter});
  CHECK(root ? S_OK : E_FAIL);

  constexpr UINT size = 16;
  ComPtr<ID3D12Resource> textures[2];
  D3D12_HEAP_PROPERTIES props{D3D12_HEAP_TYPE_DEFAULT};
  D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, size, size, 1, 1, DXGI_FORMAT_R32G32B32A32_FLOAT,
                           {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS};
  auto slot = heap->GetCPUDescriptorHandleForHeapStart();
  for (auto &texture : textures) {
    CHECK(device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                                          nullptr, IID_PPV_ARGS(&texture)));
    device->CreateUnorderedAccessView(texture.Get(), nullptr, nullptr, slot);
    slot.ptr += device->GetDescriptorHandleIncrementSize(heap_desc.Type);
  }
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint;
  UINT64 total;
  device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &total);
  auto readback = buffer(device.Get(), D3D12_HEAP_TYPE_READBACK, total, D3D12_RESOURCE_STATE_COPY_DEST);
  CHECK(readback ? S_OK : E_FAIL);
  total = (total + 511) & ~UINT64(511); // where a copy's second footprint may start
  auto upload = buffer(device.Get(), D3D12_HEAP_TYPE_UPLOAD, 2 * total, D3D12_RESOURCE_STATE_GENERIC_READ);
  CHECK(upload ? S_OK : E_FAIL);

  const struct {
    const char *mark, *from;
    UINT bits;
  } cases[] = {{"1.0f", "target", 0x3f800000}, {"0.0f", "target", 0}, {"1.0f", "source", 0x3f800000}};
  for (auto &test : cases) {
    step("%s set in what %s holds", test.mark, test.from);
    auto code = compiler.compile(shader, "mark", "cs",
                                 {std::string("MARK=") + test.mark, std::string("FROM=") + test.from});
    if (!expect(!code.empty(), "the shader does not compile"))
      return verdict();
    D3D12_COMPUTE_PIPELINE_STATE_DESC pipeline_desc{root.Get(), bytecode(code)};
    ComPtr<ID3D12PipelineState> pipeline;
    CHECK(device->CreateComputePipelineState(&pipeline_desc, IID_PPV_ARGS(&pipeline)));
    BYTE *put;
    CHECK(upload->Map(0, nullptr, (void **)&put));
    const UINT before[] = {0x3f800000, 0, 0x80000000, 0x7fc00000, 0x40490fdb};
    for (UINT y = 0; y < size; y++)
      for (UINT x = 0; x < size; x++) {
        const UINT64 at = y * footprint.Footprint.RowPitch + x * 4 * sizeof(UINT);
        value((UINT *)(put + at), x, y, before[(x + y * 3) % 5]);
        value((UINT *)(put + total + at), x + size, y + size, test.bits);
      }
    upload->Unmap(0, nullptr);
    CHECK(forget(readback.Get()));
    CHECK(allocator->Reset());
    CHECK(list->Reset(allocator.Get(), pipeline.Get()));
    ID3D12DescriptorHeap *heaps[] = {heap.Get()};
    list->SetDescriptorHeaps(1, heaps);
    list->SetComputeRootSignature(root.Get());
    list->SetComputeRootDescriptorTable(0, heap->GetGPUDescriptorHandleForHeapStart());
    for (UINT i = 0; i < 2; i++) {
      transition(list.Get(), textures[i].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST);
      D3D12_TEXTURE_COPY_LOCATION to{textures[i].Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX},
          from{upload.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
      from.PlacedFootprint = footprint;
      from.PlacedFootprint.Offset = i * total;
      list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
      transition(list.Get(), textures[i].Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    }
    list->Dispatch(size / 8, size / 8, 1);
    transition(list.Get(), textures[0].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION dst{readback.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT},
        src{textures[0].Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    dst.PlacedFootprint = footprint;
    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    transition(list.Get(), textures[0].Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    CHECK(submit(device.Get(), queue.Get(), list.Get()));
    BYTE *got;
    CHECK(readback->Map(0, nullptr, (void **)&got));
    const UINT add = test.from[0] == 's' ? size : 0;
    for (UINT y = 0; y < size; y++)
      for (UINT x = 0; x < size; x++) {
        UINT texel[4], want[4];
        value(want, x + add, y + add, test.bits);
        memcpy(texel, got + y * footprint.Footprint.RowPitch + x * sizeof(texel), sizeof(texel));
        expect(!memcmp(texel, want, sizeof(want)), "texel %u,%u is %08x %08x %08x %08x, want %08x %08x %08x %08x", x, y,
               texel[0], texel[1], texel[2], texel[3], want[0], want[1], want[2], want[3]);
      }
    readback->Unmap(0, nullptr);
  }
  return verdict();
}
