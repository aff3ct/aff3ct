.. _dec-conv-decoder-parameters:

|CONV| Decoder parameters
-------------------------

.. _dec-conv-dec-type:

``--dec-type, -D``
""""""""""""""""""

   :Type: text
   :Allowed values: ``VITERBI`` ``PLVA`` ``CHASE`` ``ML``
   :Default: ``VITERBI``
   :Examples: ``--dec-type VITERBI``

|factory::Decoder::p+type,D|

Description of the allowed values:

+--------------+------------------------------------------------------------------+
| Value        | Description                                                      |
+==============+==================================================================+
| ``VITERBI``  | Select the Viterbi algorithm from :cite:`Viterbi1967`.           |
+--------------+------------------------------------------------------------------+
| ``PLVA``     | Select the |PLVA| algorithm from :cite:`Seshadri1994`.           |
+--------------+------------------------------------------------------------------+
| ``CHASE``    | See the common :ref:`dec-common-dec-type` parameter.             |
+--------------+------------------------------------------------------------------+
| ``ML``       | See the common :ref:`dec-common-dec-type` parameter.             |
+--------------+------------------------------------------------------------------+

.. note:: Only feedforward convolutional codes are supported. The codes of
   rate lower than 1/2 (more than two polynomials) are only supported by the
   ``FAST`` implementation of the ``VITERBI`` decoder (see the
   :ref:`dec-conv-dec-implem` parameter). The |BCJR| algorithm is not
   available for this codec; for a soft-output decoder use the
   :ref:`Codec RSC <codec-rsc>` instead.

.. _dec-conv-dec-implem:

``--dec-implem``
""""""""""""""""

   :Type: text
   :Allowed values: ``FAST`` ``NAIVE`` ``STD``
   :Default: ``FAST``
   :Examples: ``--dec-implem NAIVE``

|factory::Decoder::p+implem|

Description of the allowed values (``VITERBI`` decoder):

+-----------+------------------------------------------------------------------+
| Value     | Description                                                      |
+===========+==================================================================+
| ``FAST``  | Select the |SIMD| implementation (intra-frame): the              |
|           | add-compare-select of a trellis section is computed for all the  |
|           | states at once. Any code rate :math:`1/n`. The path metrics are  |
|           | in floating-point if the |LLRs| are in floating-point and on 16  |
|           | bits if the |LLRs| are in fixed-point (8-bit or 16-bit).         |
+-----------+------------------------------------------------------------------+
| ``NAIVE`` | Select the sequential implementation (rate 1/2 only). This is    |
|           | the default when the |SIMD| instructions are not available.      |
+-----------+------------------------------------------------------------------+
| ``STD``   | Former name of ``NAIVE``, kept for compatibility.                |
+-----------+------------------------------------------------------------------+

.. note:: The ``FAST`` Viterbi decoder is a |ML| decoder for any constraint
   length. In fixed-point the path metrics never saturate: they are
   periodically renormalized and the magnitude of the input |LLRs| is bounded.
   The bound depends on the code (1396 for the default ``{0171,0133}`` code):
   it is far above the 8-bit |LLRs|. If the magnitude of at least one 16-bit
   |LLR| of a frame is higher than the bound then all the |LLRs| of the frame
   are rescaled before the decoding (the highest magnitude of the frame becomes
   the bound).

.. _dec-conv-dec-lists:

``--dec-lists, -L``
"""""""""""""""""""

   :Type: integer
   :Default: ``8``
   :Examples: ``--dec-lists 32``

|factory::Decoder_conv::p+lists,L|

References
""""""""""

.. bibliography:: references.bib
   :labelprefix: Conv-
