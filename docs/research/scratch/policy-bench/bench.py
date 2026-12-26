import sys, time
import numpy as np
import onnxruntime as ort
from onnx import TensorProto as T, helper as h, numpy_helper as nh

rng = np.random.default_rng(0)


def w(name, *shape):
    return nh.from_array((rng.standard_normal(shape) * 0.05).astype(np.float32), name)


def finish(nodes, inits, out, n_out, in_shape, name):
    g = h.make_graph(nodes, name, [h.make_tensor_value_info("x", T.FLOAT, in_shape)],
                     [h.make_tensor_value_info(out, T.FLOAT, [1, n_out])], inits)
    m = h.make_model(g, opset_imports=[h.make_opsetid("", 17)])
    m.ir_version = 9
    return m


def mlp(n_in, hidden, n_out):
    nodes, inits, prev, d = [], [], "x", n_in
    dims = list(hidden) + [n_out]
    for i, o in enumerate(dims):
        inits += [w(f"W{i}", o, d), w(f"b{i}", o)]
        nodes.append(h.make_node("Gemm", [prev, f"W{i}", f"b{i}"], [f"g{i}"], transB=1))
        prev = f"g{i}"
        if i < len(dims) - 1:
            nodes.append(h.make_node("Elu", [prev], [f"a{i}"]))
            prev = f"a{i}"
        d = o
    return finish(nodes, inits, prev, n_out, [1, n_in], "mlp")


def cnn():  # 1x58x87 depth -> 3 conv stride 2 -> 128
    nodes, inits, prev, c = [], [], "x", 1
    for i, o in enumerate((16, 32, 64)):
        inits += [w(f"K{i}", o, c, 3, 3), w(f"c{i}", o)]
        nodes.append(h.make_node("Conv", [prev, f"K{i}", f"c{i}"], [f"v{i}"],
                                 kernel_shape=[3, 3], strides=[2, 2], pads=[1, 1, 1, 1]))
        nodes.append(h.make_node("Relu", [f"v{i}"], [f"r{i}"]))
        prev, c = f"r{i}", o
    nodes.append(h.make_node("Flatten", [prev], ["f"]))
    inits += [w("Wf", 128, 64 * 8 * 11), w("bf", 128)]
    nodes.append(h.make_node("Gemm", ["f", "Wf", "bf"], ["y"], transB=1))
    return finish(nodes, inits, "y", 128, [1, 1, 58, 87], "cnn")


def bench(label, model, shape, n, threads):
    so = ort.SessionOptions()
    so.intra_op_num_threads, so.inter_op_num_threads = threads, 1
    s = ort.InferenceSession(model.SerializeToString(), so, providers=["CPUExecutionProvider"])
    x, name = np.zeros(shape, np.float32), s.get_inputs()[0].name
    for _ in range(500):
        s.run(None, {name: x})
    t = np.empty(n)
    for i in range(n):
        t0 = time.perf_counter_ns()
        s.run(None, {name: x})
        t[i] = (time.perf_counter_ns() - t0) / 1e3
    p = np.percentile(t, [50, 99, 99.9])
    print(f"{label:10s} thr={threads} p50={p[0]:8.1f} us p99={p[1]:8.1f} us "
          f"p99.9={p[2]:8.1f} us max={t.max():8.1f} us")


threads = int(sys.argv[1]) if len(sys.argv) > 1 else 1
bench("mlp256", mlp(60, (256, 256, 256), 18), (1, 60), 20000, threads)
bench("mlp512", mlp(60, (512, 512, 512), 18), (1, 60), 20000, threads)
bench("cnn_depth", cnn(), (1, 1, 58, 87), 5000, threads)
